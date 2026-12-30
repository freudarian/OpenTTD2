// Riverfold: the file that stays when the game stops. See rvui/black_box.h.
#include "rvui/black_box.h"
#include "rvui/game.h"
#include "rv/paths.h"
#include "rv/safe.h"
#include "firm.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <sstream>
#include <string_view>

namespace rvui {

using namespace rv;
namespace fs = std::filesystem;

namespace {

template <class T> std::string KindOf()
{
#ifdef _MSC_VER
	const std::string all = __FUNCSIG__;
	const std::string from = "KindOf<";
	size_t at = all.find(from) + from.size(), end = all.rfind(">(void)");
#else
	const std::string all = __PRETTY_FUNCTION__;
	const std::string from = "T = ";
	size_t at = all.find(from) + from.size(), end = all.find_first_of(";]", at);
#endif
	std::string name = rv::Cut(all, at, end - at);
	if (const size_t colon = name.rfind(':'); colon != std::string::npos) name.erase(0, colon + 1);
	return name;
}
template <class T> std::string KindIn(const T &) { return KindOf<T>(); }
template <class... T> std::string KindIn(const std::variant<T...> &v) { return std::visit([](const auto &one) { return KindIn(one); }, v); }

constexpr size_t MOST_BYTES = 600;

int64_t Seconds() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
/** "2026-12-30 14-03-22", in UTC. */
std::string Moment(int64_t seconds)
{
	const std::chrono::sys_seconds t{std::chrono::seconds(seconds)};
	const auto day = std::chrono::floor<std::chrono::days>(t);
	const std::chrono::year_month_day d{day};
	const int64_t s = (t - day).count();
	char text[40];
	std::snprintf(text, sizeof text, "%04d-%02u-%02u %02d-%02d-%02d", int(d.year()), unsigned(d.month()), unsigned(d.day()), int(s / 3600), int(s / 60 % 60), int(s % 60));
	return text;
}
std::string Whole(const fs::path &file)
{
	std::ifstream in(file, std::ios::binary);
	std::string all(size_t(BlackBox::PIECE) * 2, '\0');
	in.read(all.data(), std::streamsize(all.size()));
	all.resize(size_t(std::max<std::streamsize>(0, in.gcount())));
	return all;
}

const char *const HEAD = "Riverfold report", *const ENDING = ".txt";
const char *const EXPLAIN =
	"Nobody got this file: it only stands on your own computer. You can send it to who makes the game, or throw it away.\n"
	"It tells which program and computer this was, and what was built and clicked last. Names that you gave to companies, stations and vehicles can stand in it. Your own name, messages to others and addresses do not.\n";

} // namespace

std::string LineOf(const Command &command)
{
	Saver s;
	s(command);
	std::string out = KindIn(command.what) + " ";
	const size_t n = std::min(s.bytes.size(), MOST_BYTES);
	for (size_t i = 0; i < n; i++) { out += "0123456789abcdef"[s.bytes[i] >> 4]; out += "0123456789abcdef"[s.bytes[i] & 15]; }
	if (n < s.bytes.size()) out += "... of " + std::to_string(s.bytes.size()) + " bytes";
	return out;
}
std::optional<Command> CommandOf(const std::string &line)
{
	const size_t space = line.rfind(' ');
	const std::string text = space == std::string::npos ? "" : rv::Cut(line, space + 1);
	if (text.empty() || text.size() % 2 || text.find_first_not_of("0123456789abcdef") != std::string::npos) return {};
	std::vector<uint8_t> bytes;
	auto one = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
	for (size_t i = 0; i < text.size(); i += 2) bytes.push_back(uint8_t(one(text[i]) << 4 | one(text[i + 1])));
	Loader l(bytes);
	Command out;
	l(out);
	if (!l.Good() || !l.AtEnd()) return {};
	return out;
}

std::string WithoutUser(std::string text)
{
	auto slash = [&](size_t i) { return i < text.size() && (text[i] == '\\' || text[i] == '/'); };
	/* Windows does not care about capitals or the kind of slash, so a path can come in any form. */
	auto is = [&](size_t at, std::string_view word) {
		if (text.size() - at < word.size()) return false;
		for (size_t i = 0; i < word.size(); i++) if ((text[at + i] >= 'A' && text[at + i] <= 'Z' ? char(text[at + i] + 32) : text[at + i]) != word[i]) return false;
		return true;
	};
	for (size_t at = 0; at < text.size(); at++) {
		if (!slash(at)) continue;
		while (slash(at + 1)) at++;
		size_t from = at + 1;
		if (is(from, "users") && slash(from + 5)) from += 5; else if (is(from, "home") && slash(from + 4)) from += 4; else if (is(from, "onedrive - ")) from += 11; else continue; // Behind "OneDrive - " stands the name of an employer or a school.
		while (slash(from)) from++;
		const size_t end = std::min(text.find_first_of("\\/\n\"", from), text.size());
		text.replace(from, end - from, "...");
		at = from + 2;
	}
	return text;
}

/** Whether a path of the computer begins here: "C:\\", "\\\\server", "/home", "..\\..". A path inside a sentence always stands behind a space or a sign. */
static bool PathAt(const std::string &t, size_t i)
{
	auto letter = [&](size_t k) { return k < t.size() && ((t[k] >= 'a' && t[k] <= 'z') || (t[k] >= 'A' && t[k] <= 'Z')); };
	auto bar = [&](size_t k) { return k < t.size() && (t[k] == '\\' || t[k] == '/'); };
	const char before = i ? t[i - 1] : ' ';
	if (letter(i)) return i + 2 < t.size() && t[i + 1] == ':' && bar(i + 2) && !(uint8_t(before) >= 128 || (before >= '0' && before <= '9') || before == '_' || (i && letter(i - 1)));
	if (std::string_view(" \t\n\r\"'(=,;<[{:>|").find(before) == std::string_view::npos) return false;
	if (t[i] == '.') return i + 2 < t.size() && t[i + 1] == '.' && bar(i + 2);
	return bar(i) && i + 1 < t.size() && t[i + 1] != ' ' && t[i + 1] != '\n' && !(before == ':' && bar(i + 1)); // "https://" is an address and no path.
}

std::string WithoutPaths(const std::string &text)
{
	/* Below these two folders there is nothing but the game and the engine. */
	static const char *const OWN[] = {"riverfold", "engine"};
	std::string out;
	for (size_t at = 0; at < text.size();) {
		if (!PathAt(text, at)) { out += text[at++]; continue; }
		/* It has spaces, commas and anything else in it. So it goes on until the line ends, or a sign that no path can have, or the next path. */
		size_t end = at + 1;
		if (end + 1 < text.size() && text[end] == ':') end += 2;
		while (end < text.size() && std::string_view("\n\r\"<>|*").find(text[end]) == std::string_view::npos && !(end > at + 3 && PathAt(text, end))) end++;
		size_t from = end;
		for (size_t i = at; i < end; i++) if (text[i] == '\\' || text[i] == '/') for (const char *own : OWN) {
			size_t k = 0;
			while (own[k] && i + 1 + k < end && (text[i + 1 + k] | 32) == own[k]) k++;
			if (!own[k] && i + 1 + k < end && (text[i + 1 + k] == '\\' || text[i + 1 + k] == '/')) from = i;
		}
		out += "...";
		if (from < end) out += rv::Cut(text, from, end - from);
		at = end;
	}
	return WithoutUser(std::move(out)); // Also a piece of a path in the middle of something else.
}

BlackBox::BlackBox(fs::path folder, std::vector<std::string> about) : folder(std::move(folder)), about(std::move(about)), began(Seconds())
{
	if (this->folder.empty()) return;
	std::error_code no;
	fs::create_directories(this->folder, no);
	/* What another start left. When two games run at once, Windows does not let go of the file of the other one, and that is right. */
	for (int i = 1; i < 10; i++) {
		const fs::path left = this->folder / ("running-" + std::to_string(i) + ENDING);
		std::error_code gone;
		if (fs::exists(left, gone)) {
			fs::path mine = left;
			mine += ".left";
			fs::rename(left, mine, gone);
			if (gone) continue;
			const std::string made = this->Collect(mine, "The game stopped without saying goodbye.");
			if (this->stopped.empty()) this->stopped = made;
			fs::remove(mine, gone);
		}
		if (this->file.empty()) this->file = left;
	}
	this->Open();
}

void BlackBox::Open()
{
	if (this->file.empty()) return;
	this->out.close(); this->out.clear();
	this->out.open(this->file, std::ios::binary | std::ios::trunc);
	this->written = 0;
	if (!this->out) return;
	for (const std::string &line : this->about) this->Line(line);
	this->Line("Started at " + Moment(this->began) + " UTC");
}

void BlackBox::Line(const std::string &text)
{
	if (!this->out) return;
	std::string line = WithoutPaths(text);
	for (char &c : line) if (uint8_t(c) < 32) c = ' ';
	line += '\n';
	this->out.write(line.data(), std::streamsize(line.size()));
	this->out.flush(); // The system has it now, also when the program is gone.
	this->written += line.size();
}

void BlackBox::Note(const std::string &what)
{
	if (this->file.empty()) return;
	if (!this->out.is_open()) this->Open();
	if (this->written > PIECE) {
		/* The older half goes, the newer half stays beside the new one. */
		this->out.close();
		fs::path old = this->file;
		old += ".old";
		std::error_code no;
		fs::remove(old, no);
		fs::rename(this->file, old, no);
		this->Open();
	}
	this->Missing();
	this->Line(std::to_string(Seconds() - this->began) + " s  " + what);
}
void BlackBox::Missing()
{
	const uint32_t now = Missed();
	if (now == this->missed_shown) return;
	this->missed_shown = now;
	const char *file = MissedFirst().file;
	std::string where = file ? file : "?";
	if (const size_t bar = where.find_last_of("\\/"); bar != std::string::npos) where = Cut(where, bar + 1);
	this->Line(std::to_string(Seconds() - this->began) + " s  Something was asked for that was not there: " + std::to_string(now) + (now == 1 ? " time" : " times") + ", first in " + where + ", line " + std::to_string(MissedFirst().line));
}
void BlackBox::Before(const Command &command) { this->Note("Company " + std::to_string(command.company) + ": " + LineOf(command)); }
void BlackBox::Refused(const std::string &why) { this->Note("Refused: " + why); }

void BlackBox::Goodbye()
{
	this->out.close();
	if (this->file.empty()) return;
	std::error_code no;
	fs::path old = this->file;
	old += ".old";
	fs::remove(old, no);
	fs::remove(this->file, no);
}

std::string BlackBox::Report() { if (this->out.is_open()) this->Missing(); return this->out.is_open() ? this->Collect(this->file, "The player asked for this report.") : std::string(); }

/** Makes one readable file of the pieces, and removes the oldest reports. */
std::string BlackBox::Collect(const fs::path &from, const char *why)
{
	/* ".left" was the running file a moment ago, and its older half still has the first name. */
	const std::string base = NameOfPath(from), running = base.substr(0, base.find(ENDING) + 4);
	const fs::path old = this->folder / (running + ".old");
	std::error_code no;
	const std::string before = Whole(old), last = Whole(from);
	if (from.extension() == ".left") fs::remove(old, no);
	std::string text = std::string(HEAD) + "\n" + EXPLAIN + "\n" + why + "\n\n";
	if (!before.empty()) text += WithoutPaths(before) + "\n";
	text += WithoutPaths(last);
	const std::string moment = Moment(Seconds());
	for (int i = 1; i < 100; i++) {
		const std::string name = std::string(HEAD) + " " + moment + (i > 1 ? " " + std::to_string(i) : "") + ENDING;
		if (fs::exists(this->folder / name, no)) continue;
		std::ofstream file(this->folder / name, std::ios::binary);
		file.write(text.data(), std::streamsize(text.size()));
		file.close();
		if (!file) { fs::remove(this->folder / name, no); return ""; }
		const std::vector<std::string> all = this->Reports();
		size_t kept = 1; // This one, whatever the clock says.
		for (const std::string &one : all) if (one != name && ++kept > MOST_REPORTS) fs::remove(this->folder / one, no);
		return name;
	}
	return "";
}

void BlackBox::Crash(const fs::path::value_type *file, const char *text) noexcept
{
	if (!file || !*file) return;
	std::FILE *f = nullptr;
#ifdef _WIN32
	if (_wfopen_s(&f, file, L"ab")) return;
#else
	f = std::fopen(file, "ab");
#endif
	if (!f) return;
	std::fputs("\nThe program broke down:\n", f);
	std::fputs(text ? text : "", f);
	std::fputs("\n", f);
	std::fclose(f);
}

static bool IsReport(const std::string &name) { return name.size() > 25 && name.compare(0, 17, "Riverfold report ") == 0 && name.compare(name.size() - 4, 4, ENDING) == 0 && name.find_first_not_of("0123456789- ", 17) == name.size() - 4; }

std::vector<std::string> BlackBox::Reports() const
{
	std::vector<std::string> out;
	std::error_code error;
	if (!this->folder.empty()) for (fs::directory_iterator i(this->folder, error), end; !error && i != end && out.size() < 1000; i.increment(error)) if (std::string name = NameOfPath(i->path()); IsReport(name)) out.push_back(std::move(name));
	std::sort(out.rbegin(), out.rend());
	return out;
}
bool BlackBox::Drop(const std::string &report)
{
	std::error_code no;
	if (!IsReport(report) || !fs::remove(this->folder / report, no)) return false;
	if (this->stopped == report) this->stopped.clear();
	return true;
}

/* ---------------------------------------------------------------- The window */

Sheet MakeReports(const Shelf &shelf, const Ask &ask)
{
	(void)ask;
	Sheet s;
	s.title = "Reports"; s.icon = "Info";
	Part about;
	if (shelf.stopped) about.rows.push_back(Sentence("The last time the game stopped without saying goodbye. That can be a fault in the game, but also a computer that was switched off."));
	about.rows.push_back(Sentence(shelf.reports.empty() ? "There are no reports." : "A report tells what happened before the game stopped. It only stands on this computer: nobody gets it unless you send it.", Tone::Dim));
	if (shelf.stopped) about.rows.push_back(Sentence("Your last saved game is behind \"Continue\", as always.", Tone::Dim));
	s.parts.push_back(about);
	auto act = [](Act::Reports what, const std::string &name = "") { Act a; a.reports = what; a.report = name; return a; };
	Part go;
	go.kind = Part::Kind::Buttons;
	Button open = Press(1, "Load", "Open the folder", "To read a report, or to send it to somebody", act(Act::Reports::Folder));
	if (shelf.stopped) open.shape = Shape::Main;
	go.buttons.push_back(open);
	go.buttons.push_back(Press(2, "Edit", "Write one now", "For something strange that did not stop the game", act(Act::Reports::Write)));
	s.parts.push_back(go);
	if (shelf.reports.empty()) return s;
	Part list;
	list.kind = Part::Kind::Table;
	list.columns.resize(2);
	list.columns[0].title = "Report"; list.columns[0].widest = "Riverfold report 2026-12-30 14-03-22";
	for (size_t i = 0; i < shelf.reports.size(); i++) {
		Row row;
		row.key = i + 1;
		row.cells.resize(2);
		row.cells[0].text = shelf.reports[i].substr(0, shelf.reports[i].size() - 4);
		row.buttons.push_back(Press(1, "Bin", "", "Throw this report away", act(Act::Reports::Drop, shelf.reports[i])));
		list.rows.push_back(std::move(row));
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));
	return s;
}

} // namespace rvui
