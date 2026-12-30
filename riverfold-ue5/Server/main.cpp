// Riverfold: the program of the server without a picture. See Docs/server.md.
//   rv_server [FOLDER]                              the server. The folder is made when it is not there.
//   rv_server password game|managers|control [FOLDER]   chooses a password, for a server that starts by itself.
//   rv_server settings [FOLDER]                     everything a new world can have, as lines for server.txt.
//   rv_server control [ADDRESS]                     looks after a server that runs somewhere else.
#include "rvserver/server.h"
#include "rules_name.h"
#include "rv/paths.h"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <deque>
#include <fstream>
#include <iostream>
#ifdef _WIN32
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	include <windows.h>
#else
#	include <termios.h>
#	include <unistd.h>
#endif

using namespace rvserver;
namespace fs = std::filesystem;

namespace {

/* The same as in the game: see URvEvening. */
std::string Version() { return std::to_string(int(rv::SAVE_VERSION)) + "-" RV_RULES_NAME; }

/** Threads that wait for work. Many may ask at once, also from inside the work: who asks always helps. */
class Pool {
public:
	Pool() { const unsigned n = std::max(1u, std::min(16u, std::thread::hardware_concurrency())); for (unsigned i = 1; i < n; i++) this->threads.emplace_back([this] { this->Work(); }); }
	~Pool() { { std::lock_guard l(this->lock); this->stop = true; } this->wake.notify_all(); for (std::thread &t : this->threads) t.join(); }
	void Do(int count, const std::function<void(int)> &work)
	{
		if (count < 4 || this->threads.empty()) { for (int i = 0; i < count; i++) work(i); return; }
		auto job = std::make_shared<Job>();
		job->count = count; job->work = &work; job->left = count;
		{ std::lock_guard l(this->lock); this->jobs.push_back(job); }
		this->wake.notify_all();
		Help(*job);
		std::unique_lock l(job->lock);
		job->done.wait(l, [&] { return job->left == 0; });
	}
private:
	struct Job { int count = 0; const std::function<void(int)> *work = nullptr; std::atomic<int> next{0}; int left = 0; std::mutex lock; std::condition_variable done; };
	std::vector<std::thread> threads;
	std::deque<std::shared_ptr<Job>> jobs;
	std::mutex lock;
	std::condition_variable wake;
	bool stop = false;
	static void Help(Job &job)
	{
		int did = 0;
		for (int i; (i = job.next++) < job.count; did++) (*job.work)(i);
		if (!did) return;
		std::lock_guard l(job.lock);
		if ((job.left -= did) == 0) job.done.notify_all();
	}
	void Work()
	{
		std::unique_lock l(this->lock);
		for (;;) {
			this->wake.wait(l, [&] { return this->stop || !this->jobs.empty(); });
			if (this->stop) return;
			const std::shared_ptr<Job> job = this->jobs.front();
			if (job->next >= job->count) { this->jobs.pop_front(); continue; }
			l.unlock();
			Help(*job);
			l.lock();
		}
	}
};

std::atomic<bool> stop{false};
std::atomic<bool> ended{false};
#ifdef _WIN32
BOOL WINAPI Ends(DWORD)
{
	/* When the window is closed, Windows ends the program as soon as this returns, or after some seconds. */
	stop = true;
	while (!ended) Sleep(20);
	return TRUE;
}
void ShowTyping(bool show)
{
	const HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
	DWORD mode = 0;
	if (GetConsoleMode(in, &mode)) SetConsoleMode(in, show ? mode | ENABLE_ECHO_INPUT : mode & ~DWORD(ENABLE_ECHO_INPUT));
}
bool ReadLine(std::string &out)
{
	const HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
	DWORD mode = 0;
	if (!GetConsoleMode(in, &mode)) return bool(std::getline(std::cin, out)); // From a file or another program.
	std::wstring wide;
	for (;;) {
		wchar_t part[256];
		DWORD got = 0;
		if (!ReadConsoleW(in, part, 256, &got, nullptr) || !got) return false;
		wide.append(part, got);
		if (wide.back() == L'\n') break;
	}
	while (!wide.empty() && (wide.back() == L'\n' || wide.back() == L'\r')) wide.pop_back();
	out.assign(size_t(WideCharToMultiByte(CP_UTF8, 0, wide.data(), int(wide.size()), nullptr, 0, nullptr, nullptr)), 0);
	WideCharToMultiByte(CP_UTF8, 0, wide.data(), int(wide.size()), out.data(), int(out.size()), nullptr, nullptr);
	return true;
}
void Prepare() { SetConsoleOutputCP(CP_UTF8); SetConsoleCtrlHandler(Ends, TRUE); }
#else
termios usual{};
bool changed = false;
void ShowTyping(bool show)
{
	termios now{};
	if (tcgetattr(STDIN_FILENO, &now)) return;
	if (!changed) { usual = now; changed = true; }
	if (show) now.c_lflag |= ECHO; else now.c_lflag &= ~tcflag_t(ECHO);
	tcsetattr(STDIN_FILENO, TCSANOW, &now);
}
bool ReadLine(std::string &out) { return bool(std::getline(std::cin, out)); }
void Prepare() { std::signal(SIGINT, [](int) { stop = true; }); std::signal(SIGTERM, [](int) { stop = true; }); std::signal(SIGPIPE, SIG_IGN); }
#endif

/** What is typed, line after line, without holding up the rest. */
struct Typing {
	std::mutex lock;
	std::deque<std::string> lines;
	std::atomic<bool> closed{false};
	static std::shared_ptr<Typing> Begin()
	{
		auto t = std::make_shared<Typing>();
		/* Nothing can wake a thread that waits for the keyboard, so it is left alone, and holds what it needs itself. */
		std::thread([t] { std::string line; while (ReadLine(line)) { while (!line.empty() && line.back() == '\r') line.pop_back(); std::lock_guard l(t->lock); t->lines.push_back(line); } t->closed = true; }).detach();
		return t;
	}
	bool Next(std::string &out) { std::lock_guard l(this->lock); if (this->lines.empty()) return false; out = std::move(this->lines.front()); this->lines.pop_front(); return true; }
};

void Print(const std::string &text) { if (text.empty()) return; std::fwrite(text.data(), 1, text.size(), stdout); std::fflush(stdout); }
int Fails(const std::string &why) { Print(why + "\n"); return 1; }
/** The program ends without waiting for the keyboard. */
[[noreturn]] void Finish(int code) { ShowTyping(true); std::fflush(nullptr); ended = true; std::_Exit(code); }

/** The choices of the owner. Writes the file for a new server. */
std::string PlanOf(const fs::path &folder, Plan &plan, bool &fresh)
{
	std::error_code error;
	fs::create_directories(folder / "addons", error);
	fs::create_directories(folder / "saves", error);
	if (error) return "The folder cannot be made.";
	const fs::path file = folder / "server.txt";
	fresh = !fs::exists(file, error);
	if (fresh) { std::ofstream out(file, std::ios::binary); out << FirstPlan(); if (!out) return "server.txt cannot be written."; }
	std::ifstream in(file, std::ios::binary);
	if (!in) return "server.txt cannot be read.";
	const std::string no = ReadPlan(std::string((std::istreambuf_iterator<char>(in)), {}), plan);
	return no.empty() ? "" : "server.txt: " + no;
}

int Choose(const std::string &which, const fs::path &folder)
{
	if (which != "game" && which != "managers" && which != "control") return Fails("Say which one: rv_server password game, managers or control");
	Plan plan;
	bool fresh = false;
	if (const std::string no = PlanOf(folder, plan, fresh); !no.empty()) return Fails(no);
	Keys keys;
	if (!ReadKeys(folder, keys)) return Fails("The file \"passwords\" is damaged. Remove it first.");
	Print("The new password. It is not shown. Nothing: no password any more.\n");
	ShowTyping(false);
	std::string one, two;
	const bool read = ReadLine(one);
	if (read && !one.empty()) { Print("The same again.\n"); ReadLine(two); }
	ShowTyping(true);
	if (!read) return Fails("Nothing has changed.");
	if (one != two) return Fails("These are not the same. Nothing has changed.");
	if (const std::string no = SetKey(keys, which, one); !no.empty()) return Fails(no);
	if (const std::string no = WriteKeys(folder, keys); !no.empty()) return Fails(no);
	Print("Done. It counts when the server starts again.\n");
	return 0;
}

int Control(std::string address)
{
	if (address.empty()) address = "127.0.0.1";
	if (address.find(':') == std::string::npos) address += ":" + std::to_string(rv::online::PORT + 1);
	Remote remote(address);
	auto typing = Typing::Begin();
	Remote::State was = Remote::State::Calling;
	Print("Calling " + address + "\n");
	for (;;) {
		remote.Update();
		Print(remote.Fresh());
		if (const auto now = remote.Stands(); now != was) {
			was = now;
			if (now == Remote::State::NeedsPassword) { ShowTyping(false); Print("The password. It is not shown.\n"); }
			if (now == Remote::State::In) Print("You are in. Type help to see what you can do, and leave to go away: the server goes on.\n");
			if (now == Remote::State::Ended) { Print(remote.Why() + "\n"); Finish(1); }
		}
		std::string line;
		while (typing->Next(line)) {
			if (remote.Stands() == Remote::State::NeedsPassword) { ShowTyping(true); remote.Password(line); }
			else if (line == "leave") Finish(0);
			else remote.Type(line);
		}
		if (stop) Finish(0);
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
	}
}

} // namespace

int main(int count, char **args)
{
	Prepare();
	std::vector<std::string> words(args + 1, args + count);
	const std::string first = words.empty() ? "" : words[0];
	auto folder = [&](size_t at) { return words.size() > at ? fs::path(words[at]) : fs::path("riverfold-server"); };
	if (first == "control") return Control(words.size() > 1 ? words[1] : "");
	if (first == "password") return Choose(words.size() > 1 ? words[1] : "", folder(2));
	if (first == "--help" || first == "help") { Print("rv_server [FOLDER]\nrv_server password game|managers|control [FOLDER]\nrv_server settings [FOLDER]\nrv_server control [ADDRESS]\n"); return 0; }

	Plan plan;
	bool fresh = false;
	const fs::path where = folder(first == "settings" ? 1 : 0);
	if (const std::string no = PlanOf(where, plan, fresh); !no.empty()) return Fails(no);
	if (first == "settings") { Print(AllSettings(plan)); return 0; }
	if (fresh) Print("A new server. Its choices are in server.txt, for the next start.\n");

	static Pool pool;
	int code = 0;
	{
		Server server(where, plan, Version(), [](int n, const std::function<void(int)> &work) { pool.Do(n, work); });
		Print("Riverfold server, " + Version() + "\nIt opens the world.\n");
		const std::string no = server.Begin();
		Print(server.Fresh());
		if (!no.empty()) { Print(no + "\n"); code = 1; }
		else {
			Print("Type help to see what you can do.\n");
			auto typing = Typing::Begin();
			auto last = std::chrono::steady_clock::now();
			bool hidden = false;
			while (!server.Over()) {
				std::string line;
				if (typing->Next(line)) server.Type(line);
				if (stop) server.Stop();
				const auto now = std::chrono::steady_clock::now();
				server.Update(std::min(0.25, std::chrono::duration<double>(now - last).count())); // After a long wait the time does not run after it.
				last = now;
				Print(server.Fresh());
				if (server.AsksPassword() != hidden) { hidden = !hidden; ShowTyping(!hidden); }
				std::this_thread::sleep_until(now + std::chrono::milliseconds(16));
			}
		}
	}
	Finish(code);
}
