// Riverfold: the files of a server: passwords and saved games.
#include "rvserver/server.h"
#include <chrono>
#include <fstream>
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

namespace rvserver {

using namespace rv;
namespace fs = std::filesystem;

static fs::path With(fs::path p, const char *end) { p += end; return p; }

void OwnFile(const fs::path &file)
{
#ifndef _WIN32
	if (const int f = ::open(file.c_str(), O_CREAT | O_WRONLY | O_CLOEXEC, S_IRUSR | S_IWUSR); f >= 0) ::close(f);
	std::error_code error;
	fs::permissions(file, fs::perms::owner_read | fs::perms::owner_write, error); // It may be there already.
#else
	(void)file; // Windows gives a file the rights of its folder.
#endif
}

static bool WriteWhole(const fs::path &file, const std::vector<uint8_t> &bytes, bool secret)
{
	const fs::path fresh = With(file, ".new");
	std::error_code error;
	{
		if (secret) { fs::remove(fresh, error); OwnFile(fresh); } // Never open for others, not even for a moment.
		std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
		out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
		out.close();
		if (!out) return false;
	}
	fs::rename(fresh, file, error);
	return !error;
}

bool ReadKeys(const fs::path &folder, Keys &out)
{
	std::error_code error;
	const fs::path file = folder / "passwords";
	if (!fs::exists(file, error) && !error) { out = Keys(); return true; }
	std::ifstream in(file, std::ios::binary);
	const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
	std::vector<uint8_t> inside;
	if (!in || !Unseal(bytes, inside)) return false;
	Loader l(inside);
	Keys k;
	l(k);
	if (!l.Good() || !l.AtEnd()) return false;
	out = k;
	return true;
}
std::string SetKey(Keys &keys, const std::string &which, const std::string &password)
{
	const size_t least = which == "game" ? 4 : 10; // The other two open more, and nobody types them every evening.
	if (!password.empty() && password.size() < least) return "This password is too short: use at least " + std::to_string(least) + " letters. Nothing has changed.";
	(which == "game" ? keys.game : which == "managers" ? keys.managers : keys.control) = password.empty() ? secret::Lock() : secret::LockFor(password);
	return "";
}

std::string WriteKeys(const fs::path &folder, const Keys &keys)
{
	Saver s;
	s(keys);
	return WriteWhole(folder / "passwords", Sealed(std::move(s)), true) ? "" : "The passwords could not be written to the disk.";
}

bool OwnKey(const fs::path &folder, secret::Key &out)
{
	std::error_code error;
	const fs::path file = folder / "computer key";
	if (fs::exists(file, error)) {
		std::ifstream in(file, std::ios::binary);
		const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
		if (!in || bytes.size() != out.size()) return false;
		std::copy(bytes.begin(), bytes.end(), out.begin());
		return true;
	}
	if (error) return false;
	out = secret::RandomKey();
	return WriteWhole(file, {out.begin(), out.end()}, true);
}

/* ---------------------------------------------------------------- Saved games */

Keeper::Keeper(Parallel parallel) : parallel(std::move(parallel)), thread([this] { this->Run(); }) {}
Keeper::~Keeper()
{
	{ const std::lock_guard hold(this->lock); this->stop = true; }
	this->wake.notify_all();
	this->thread.join();
}
void Keeper::Keep(const fs::path &file, const std::string &name, std::shared_ptr<const Frozen> game, std::vector<uint8_t> book, bool tell)
{
	{ const std::lock_guard hold(this->lock); this->tasks.push_back({file, name, std::move(game), std::move(book), tell}); }
	this->wake.notify_all();
}
void Keeper::Wait() { std::unique_lock hold(this->lock); this->still.wait(hold, [this] { return this->tasks.empty() && !this->busy; }); }
std::vector<Keeper::Done> Keeper::Fresh() { const std::lock_guard hold(this->lock); std::vector<Done> out; out.swap(this->done); return out; }

void Keeper::Run()
{
	std::unique_lock hold(this->lock);
	while (true) {
		this->wake.wait(hold, [this] { return this->stop || !this->tasks.empty(); });
		if (this->tasks.empty()) return;
		Task t = std::move(this->tasks.front());
		this->tasks.pop_front();
		this->busy = true;
		hold.unlock();
		SaveCard card;
		card.name = t.name;
		card.saved = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		/* The card shows the company of a player, if there is one. In the game at home that is the one that the player there gets. */
		uint8_t company = 0;
		for (auto &[id, c] : t.game->economy.companies) if (!company || (!c.computer && t.game->economy.companies.find(company)->second.computer)) company = id;
		std::string problem;
		if (WriteSave(t.file, Pack(*t.game, std::move(card), company, this->parallel), problem)) {
			problem.clear();
			t.book.insert(t.book.begin(), company); // As the game itself does: see GameLoop.
			if (!WriteWhole(With(t.file, ".players"), t.book, true)) problem = "The game is saved, but not who plays in it.";
		} else if (problem.empty()) problem = "The game could not be saved.";
		t.game = nullptr;
		hold.lock();
		this->done.push_back({t.name, problem, t.tell});
		this->busy = false;
		this->still.notify_all();
	}
}

} // namespace rvserver
