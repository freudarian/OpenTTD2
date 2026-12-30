// Riverfold: the report after the game stopped.
#include "rvui/black_box.h"
#include "rvui/game.h"
#include "rvui/start.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace rvui {

using namespace rv;
namespace fs = std::filesystem;

static int bad = 0;
static void Check(bool good, const std::string &what, double value = 0) { std::printf("%s  %s (%.4g)\n", good ? "ok  " : "FAIL", what.c_str(), value); bad += !good; }
static std::string Read(const fs::path &p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static bool Has(const std::string &all, const std::string &what) { return all.find(what) != std::string::npos; }

static void TestLines()
{
	Command c;
	c.company = 3;
	NameCompany name;
	name.name = "Köln & Co";
	c.what = EconomyCommand{name};
	const std::string line = LineOf(c);
	const auto back = CommandOf("12 s  Company 3: " + line);
	Check(line.compare(0, 12, "NameCompany ") == 0 && back && back->company == 3 && LineOf(*back) == line, "a command and back: " + line);
	Check(LineOf(Command{0, Undo{}, 1}).compare(0, 5, "Undo ") == 0, "another: " + LineOf(Command{0, Undo{}, 1}));
	Check(!CommandOf("") && !CommandOf("Undo zz") && !CommandOf("Undo 00") && !CommandOf("Undo ffffffffff"), "nonsense is no command");
	PutScript long_one;
	long_one.lines.assign(400, "a long line of a story");
	c.what = ScriptCommand{long_one};
	Check(LineOf(c).size() < 1300 && Has(LineOf(c), " bytes") && !CommandOf(LineOf(c)), "a long one is cut off", double(LineOf(c).size()));
	Check(WithoutUser("C:\\Users\\Ann Lee\\Game\\a.cpp, C:\\Users\\Bo\\b") == "C:\\Users\\...\\Game\\a.cpp, C:\\Users\\...\\b" && WithoutUser("/home/ann/x") == "/home/.../x" && WithoutUser("C:\\Users\\Ann") == "C:\\Users\\...", "without the name of the player");
	Check(WithoutUser("c:\\users\\ann\\x, C:/USERS/Ann/x, \\\\pc\\Users\\\\Bo\\\\x") == "c:\\users\\...\\x, C:/USERS/.../x, \\\\pc\\Users\\\\...\\\\x", "in any capitals and slashes");
	Check(WithoutUser("C:\\Users\\Ann\\OneDrive - Smith & Co\\Game\\a.cpp") == "C:\\Users\\...\\OneDrive - ...\\Game\\a.cpp" && WithoutUser("D:\\onedrive - School") == "D:\\onedrive - ..." && WithoutUser("the users/home of /usersx/a") == "the users/home of /usersx/a" && WithoutUser("/").size() == 1, "without the name of an employer");
	auto gone = [](const std::string &from, const std::string &to) { if (WithoutPaths(from) != to) std::printf("     \"%s\" became \"%s\"\n", from.c_str(), WithoutPaths(from).c_str()); return WithoutPaths(from) == to; };
	Check(gone("C:\\Users\\Ann Lee\\Game\\a.cpp, D:\\Users\\Bo\\b", "......") && gone("/home/ann/x", "...") && gone("at C:\\Users\\Ann\nnext", "at ...\nnext"), "no path of the computer");
	Check(gone("c:\\users\\ann\\x", "...") && gone("c:/users/ann/x", "...") && gone("\\\\server\\ann\\x", "...") && gone("\"/Users/ann/x\" is gone", "\"...\" is gone"), "written in another way");
	Check(gone("C:\\Users\\Ann\\OneDrive - employer\\Riverfold\\Saved\\a.sav", "...\\Riverfold\\Saved\\a.sav") && gone("../../../RIVERFOLD/Content/a", ".../RIVERFOLD/Content/a") && gone("[D:\\build\\UE5\\Engine\\Source\\a.cpp:120]", "[...\\Engine\\Source\\a.cpp:120]"), "the folder of the game and of the engine stays");
	Check(gone("C:\\Riverfold fan\\x", "...") && gone("D:\\Riverfold\\a, C:\\Users\\Ann\\b", "...\\Riverfold\\a, ..."), "a name that is like it does not");
	Check(gone("12 km/h, 3 / 4, and/or, https://example.org/a, C: and 10:5", "12 km/h, 3 / 4, and/or, https://example.org/a, C: and 10:5"), "other texts stay as they are");
}

static void TestMissed()
{
	const fs::path dir = fs::temp_directory_path() / "rv-box-missed";
	fs::remove_all(dir);
	const std::map<int, int> none;
	BlackBox box(dir, {"Riverfold 32"});
	box.Note("one");
	Check(!Has(Read(box.File()), "was not there"), "nothing is missed");
	ItemOf(none, 5);
	box.Note("two");
	box.Note("three");
	const std::string text = Read(box.File());
	Check(Has(text, "not there: 1 time, first in black_box.cpp, line ") && text.find("not there") == text.rfind("not there"), "what was missed is told once, with its place");
	ItemOf(none, 5);
	Check(Has(Read(dir / box.Report()), "not there: 2 times, first in black_box.cpp"), "and in a report");
	box.Goodbye();
	Missed() = 0;
	fs::remove_all(dir);
}

static void TestBox()
{
	const fs::path dir = fs::temp_directory_path() / "rv-box";
	fs::remove_all(dir);
	{
		BlackBox box(dir, {"Riverfold 30"});
		Check(box.Stopped().empty() && box.Reports().empty() && fs::exists(box.File()), "the first start has no report");
		box.Note("Opens a window");
		box.Goodbye();
		Check(fs::is_empty(dir), "a good end leaves nothing");
	}
	{
		BlackBox box(dir, {"Riverfold 30", "Computer at C:\\Users\\Ann\\x"});
		box.Before(Command{0, Undo{}, 2});
		box.Refused("There is nothing\nto undo.");
		BlackBox::Crash(box.File().c_str(), "Access violation in C:\\Users\\Ann\\Riverfold.exe");
	}
	std::string first;
	{
		BlackBox box(dir, {"Riverfold 30"});
		first = box.Stopped();
		const std::string all = Read(dir / first);
		Check(!first.empty() && box.Reports() == std::vector<std::string>{first}, "after a bad end there is one: " + first);
		Check(Has(all, "Riverfold 30\n") && Has(all, "Company 2: Undo ") && Has(all, "Refused: There is nothing to undo.") && Has(all, "Access violation") && Has(all, "Nobody got this file"), "it tells all");
		Check(!Has(all, "Ann"), "but not who the player is");
		/* Asked for by the player, while all goes well. */
		const std::string own = box.Report();
		Check(!own.empty() && Has(Read(dir / own), "The player asked") && box.Reports().size() == 2, "a report on request");
		Check(!box.Drop("../secret.txt") && !box.Drop("running-1.txt") && box.Drop(first) && box.Stopped().empty() && box.Reports().size() == 1, "one is thrown away, and nothing else can be");
		box.Goodbye();
	}
	/* A long evening: the file stays small, and the newest lines are there. */
	{
		BlackBox box(dir, {"Riverfold 30"});
		for (int i = 0; i < 20000; i++) box.Note("Line " + std::to_string(i) + " of a long evening");
	}
	{
		BlackBox box(dir, {});
		const std::string all = Read(dir / box.Stopped());
		Check(all.size() < 2 * BlackBox::PIECE + 4096 && all.size() > BlackBox::PIECE && Has(all, "Line 19999 ") && Has(all, "Line 16500 ") && !Has(all, "Line 100 "), "a long evening", double(all.size()));
		Check(fs::exists(box.File()) && !fs::exists(dir / "running-1.txt.old") && !fs::exists(dir / "running-1.txt.left"), "and nothing is left of it");
		box.Goodbye();
	}
	for (int i = 0; i < 14; i++) BlackBox box(dir, {});
	BlackBox last(dir, {});
	Check(last.Reports().size() == BlackBox::MOST_REPORTS, "not more than ten", double(last.Reports().size()));
	last.Goodbye();
	last.Note("After all");
	Check(Has(Read(last.File()), "After all"), "a goodbye that was too early");
	last.Goodbye();
	/* Nowhere to write. */
	std::ofstream(dir / "file") << "x";
	BlackBox none({}, {"a"}), blocked(dir / "file", {"a"});
	none.Note("a"); blocked.Note("b"); none.Goodbye(); blocked.Goodbye();
	Check(none.Report().empty() && blocked.Report().empty() && blocked.Reports().empty(), "without a folder nothing happens");
#ifndef _WIN32
	/* A real one: a program that breaks down. */
	if (const pid_t child = fork(); child == 0) {
		BlackBox box(dir, {"The child"});
		box.Before(Command{0, Undo{}, 7});
		std::raise(SIGKILL);
	} else { int how = 0; waitpid(child, &how, 0); }
	BlackBox after(dir, {});
	Check(Has(Read(dir / after.Stopped()), "Company 7: Undo"), "a program that was killed left its last line");
	after.Goodbye();
#endif
	fs::remove_all(dir);
}

static void TestWindow()
{
	Shelf shelf;
	Ask ask;
	ask.window = Window::Reports;
	auto act = [&](int32_t id) { const Sheet s = Make(shelf, ask); for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return b.act; return Act(); };
	Check(!Make(shelf, ask).gone && act(1).reports == Act::Reports::Folder && act(2).reports == Act::Reports::Write && !act(1).Nothing(), "the window, with nothing in it");
	shelf.reports = {"Riverfold report 2026-12-30 14-03-22.txt"}; shelf.stopped = true;
	const Sheet s = Make(shelf, ask);
	Check(s.parts.back().rows.size() == 1 && s.parts.back().rows[0].buttons[0].act.report == shelf.reports[0] && s.parts[0].rows.size() == 3, "and with a report");
}

} // namespace rvui

int main()
{
	using namespace rvui;
	TestLines();
	TestMissed(); TestBox();
	TestWindow();
	std::printf("%d failed\n", bad);
	return bad ? 1 : 0;
}
