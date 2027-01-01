// Riverfold: a whole evening, from the menu and back to it. See Docs/loop.md.
#include "rvui/loop.h"
#include "rv/paths.h"
#include <algorithm>
#include <chrono>
#include <fstream>

namespace rvui {

using namespace rv;
namespace fs = std::filesystem;

static std::string Small(std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); return s; }
static fs::path With(fs::path p, const char *end) { p += end; return p; }
static fs::path Players(const fs::path &file) { return With(file, ".players"); } // Who plays which company, beside the save.
static fs::path Worlds(const fs::path &file) { return With(file, ".world"); } // Which world it is, and whether the game put it aside by itself.
static std::string NewId()
{
	static std::atomic<uint32_t> count{0};
	return std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + "-" + std::to_string(++count);
}
static void WriteWorld(const fs::path &file, const std::string &world, bool aside, bool idle, uint64_t began)
{
	std::ofstream out(Worlds(file), std::ios::binary | std::ios::trunc);
	out << world << '\n' << (aside ? "aside" : "") << '\n' << (idle ? "idle" : "") << '\n' << began << '\n';
}
/** The same game once more, under another name and as old as it was. */
static bool CopyAs(const fs::path &path, const fs::path &to, const std::string &name, std::string &problem)
{
	const fs::path fresh = With(to, ".new");
	std::vector<uint8_t> bytes;
	std::error_code error;
	/* A newest one that is damaged can't be opened: then the one before it is the game. */
	const fs::path from = !WholeSave(path) && WholeSave(OlderSave(path)) ? OlderSave(path) : path;
	const auto when = fs::last_write_time(from, error);
	if (error || !ReadSave(from, bytes, problem) || !NameSave(bytes, name, problem)) { problem = "This saved game can't get another name."; return false; }
	if (!WriteWhole(fresh, bytes, problem)) return false;
	fs::last_write_time(fresh, when, error); // It is as old as it was: "Continue" takes the newest.
	fs::rename(fresh, to, error);
	if (error) { fs::remove(fresh, error); problem = "The new file can't be written."; return false; }
	return true;
}

/* ---------------------------------------------------------------- Files */

std::string GameLoop::FileFor(const std::string &name)
{
	std::string out;
	for (const char c : name) {
		const unsigned char u = static_cast<unsigned char>(c);
		out += u < 32 || u == 127 || std::string_view("\\/:*?\"<>|").find(c) != std::string_view::npos ? ' ' : c;
		if (out.size() > 1 && out.back() == ' ' && out[out.size() - 2] == ' ') out.pop_back();
	}
	/* Not in the middle of a letter. */
	if (out.size() > 80) { size_t end = 80; while (end > 0 && (static_cast<unsigned char>(out[end]) & 0xC0) == 0x80) end--; out.resize(end); }
	while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
	while (!out.empty() && (out.front() == ' ' || out.front() == '.')) out.erase(out.begin());
	/* Windows keeps these names for itself, also with something behind a dot. */
	const std::string low = Small(out.substr(0, out.find('.')));
	bool taken = low == "con" || low == "prn" || low == "aux" || low == "nul";
	for (const char *port : {"com", "lpt"}) taken |= low.size() == 4 && low.starts_with(port) && low[3] >= '0' && low[3] <= '9';
	/* And these are for the game itself, which writes over them. */
	const std::string whole = Small(out);
	taken |= whole == QUICK || whole == LAST || whole.starts_with(AUTOSAVE);
	return taken ? "Game " + out : out;
}
fs::path GameLoop::PathOf(const std::string &file) const { return this->setup.saves / PathOfText(file + END); }

/** Whether another game has this name already. Large and small letters are the same. */
bool GameLoop::Known(const std::string &name, const std::string &except) const
{
	auto same = [&](const std::string &n, const std::string &file) { return file != except && Small(n) == Small(name); };
	for (const SavedGame &s : this->saves) if (same(s.card.name, s.file)) return true;
	for (const Write &w : this->line) if (same(w.name, w.file)) return true;
	return this->writing && same(this->writing->what.name, this->writing->what.file);
}

/** Names that some computer may take for the same: only there it is known which letters are the large ones of which. */
static std::string Loose(const std::string &s)
{
	std::string out;
	for (const char c : Small(s)) if (static_cast<unsigned char>(c) < 128) out += c; else if (out.empty() || out.back() != '?') out += '?';
	return out;
}

/** A file that nobody uses yet, so nothing is ever written over. The disk knows best which names are the same there. */
std::string GameLoop::FreeFile(const std::string &name) const
{
	const std::string file = FileFor(name);
	if (file.empty()) return "";
	for (int k = 1;; k++) {
		const std::string tried = k == 1 ? file : file + " " + std::to_string(k);
		std::error_code error;
		bool used = fs::exists(this->PathOf(tried), error) || error || fs::exists(OlderSave(this->PathOf(tried)), error) || error;
		for (const SavedGame &s : this->saves) used |= Loose(s.file) == Loose(tried);
		for (const Write &w : this->line) used |= Loose(w.file) == Loose(tried);
		if (this->writing) used |= Loose(this->writing->what.file) == Loose(tried);
		if (!used) return tried;
		if (k > 9999) return "";
	}
}

/** Runs on any thread. */
static std::vector<SavedGame> ReadAll(const fs::path &folder)
{
	std::vector<SavedGame> saves;
	const auto path_of = [&](const std::string &file) { return folder / PathOfText(file + GameLoop::END); };
	std::error_code error;
	std::map<std::string, fs::path> found; // By name. The older one only when the newer one is gone.
	for (fs::directory_iterator i(folder, error), end; !error && i != end; i.increment(error)) {
		std::string name;
		if (std::error_code odd; !i->is_regular_file(odd)) continue;
		if (!TextOfPath(i->path().filename(), name)) continue;
		const bool old = name.ends_with(".old");
		if (old) name.resize(name.size() - 4);
		if (!name.ends_with(GameLoop::END)) continue;
		name.resize(name.size() - std::string_view(GameLoop::END).size());
		if (name.empty()) continue;
		if (old) found.emplace(name, i->path()); else found[name] = i->path();
	}
	for (const auto &[name, path] : found) {
		SavedGame s;
		s.file = name;
		const auto when = fs::last_write_time(path, error);
		if (!error) s.written = int64_t(when.time_since_epoch().count());
		if (ReadCard(path, s.card, s.problem)) s.problem.clear();
		else if (SaveCard old; path == path_of(name) && ReadCard(OlderSave(path), old, s.problem)) { s.card = old; s.problem.clear(); }
		if (s.card.name.empty()) s.card.name = name;
		if (std::ifstream in(Worlds(path_of(name)), std::ios::binary); in) {
			std::string more;
			std::getline(in, s.world); std::getline(in, more);
			s.put_aside = more == "aside";
			more.clear(); std::getline(in, more);
			s.idle = more == "idle";
			if (!(in >> s.began)) s.began = 0;
		}
		saves.push_back(std::move(s));
	}
	std::sort(saves.begin(), saves.end(), [](const SavedGame &a, const SavedGame &b) { return a.written != b.written ? a.written > b.written : a.card.saved != b.card.saved ? a.card.saved > b.card.saved : a.file < b.file; });
	return saves;
}

void GameLoop::Read()
{
	std::error_code error;
	this->looked = fs::last_write_time(this->setup.saves, error); // Before reading: what comes meanwhile is seen the next time.
	this->saves = ReadAll(this->setup.saves);
	if (this->writing) this->writing->stale = true;
}

/** A scenario from the web (finds.cpp names its file) in which nobody has saved yet: the menu offers to go on with what the player played, not with this. */
static bool IsNew(const SavedGame &s) { return s.file.starts_with("Scenario ") && s.world.empty(); }

std::string GameLoop::NewestFile() const
{
	if (!this->line.empty()) return this->line.back().file;
	if (this->writing) return this->writing->what.file;
	for (const SavedGame &s : this->saves) if (s.problem.empty() && !IsNew(s)) return s.file;
	return "";
}
bool GameLoop::Has(const std::string &file) const
{
	for (const SavedGame &s : this->saves) if (s.file == file) return true;
	for (const Write &w : this->line) if (w.file == file) return true;
	return this->writing && this->writing->what.file == file;
}

/* ---------------------------------------------------------------- Beginning and end */

GameLoop::GameLoop(Setup choices) : together(choices.version, choices.parallel), setup(std::move(choices))
{
	std::error_code error;
	fs::create_directories(this->setup.saves, error);
	this->together.shelf = this->setup.shelf;
	this->together.tell = [this](std::string text) { this->Tell(std::move(text), false); };
	this->together.fresh = [this] { this->number++; };
	this->together.keep = [this](std::shared_ptr<const Frozen> game, std::vector<uint8_t> book) { this->Keep(std::move(game), std::move(book)); };
	this->Read();
}

GameLoop::~GameLoop()
{
	this->Drop();
	for (auto &j : this->dropped) if (j->thread.joinable()) j->thread.join();
	while (this->writing || !this->line.empty()) { this->Work(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
	this->together.keep = nullptr; this->together.fresh = nullptr; this->together.leaving = nullptr; this->together.tell = nullptr;
}

void GameLoop::Open(Window window)
{
	Ask a;
	a.window = window; a.company = this->together.Company(); a.player = this->together.Player();
	this->windows.push_back(a);
}
bool GameLoop::Take(Message &out) { if (this->messages.empty()) return false; out = std::move(this->messages.front()); this->messages.pop_front(); return true; }
bool GameLoop::Take(Ask &out) { if (this->windows.empty()) return false; out = std::move(this->windows.front()); this->windows.pop_front(); return true; }

bool GameLoop::Touched() const { const World *w = this->Now(); return w && (this->changed || w->tick != this->clean); }
void GameLoop::Clean(const std::string &file) { this->from = file; this->changed = false; this->clean = this->Now() ? this->Now()->tick : 0; }

/* ---------------------------------------------------------------- Worlds on their way */

void GameLoop::Drop()
{
	if (!this->job) return;
	this->job->stop = true;
	this->dropped.push_back(std::move(this->job));
}

void GameLoop::Begin(std::unique_ptr<Job> next, bool go)
{
	this->Drop();
	if (this->together.Is() == Together::Role::Joining) this->together.Leave();
	this->job = std::move(next);
	this->enter = go;
	this->Work();
}

/** The newest saved game that is whole, or the first game. For the menu. */
void GameLoop::Newest()
{
	auto j = std::make_unique<Job>();
	for (const SavedGame &s : this->saves) if (s.problem.empty() && !IsNew(s)) j->files.push_back(s.file);
	const std::string now = this->NewestFile();
	if (!now.empty() && (j->files.empty() || j->files[0] != now)) { std::erase(j->files, now); j->files.insert(j->files.begin(), now); }
	if (!this->from.empty() && this->Has(this->from)) { std::erase(j->files, this->from); j->files.insert(j->files.begin(), this->from); }
	j->first = true;
	this->Begin(std::move(j), false);
}

void GameLoop::Work()
{
	/* One file after the other, in the order in which they were asked for. */
	if (this->writing && this->writing->over) {
		this->writing->thread.join();
		const auto done = std::move(this->writing);
		this->writing = nullptr;
		if (done->listed && !done->stale) this->saves = std::move(done->found); else this->Read();
		if (done->problem.empty()) { if (done->what.tell) this->Tell("The game is saved.", true); }
		else {
			this->Tell(done->problem, false);
			if (this->from == done->what.file) this->changed = true;
			if (this->closing) { this->closing = false; this->failed = true; this->Tell("The game was not saved. Quit again to close it without saving.", false); }
		}
	}
	if (!this->writing && !this->line.empty()) {
		this->writing = std::make_unique<Writing>();
		this->writing->what = std::move(this->line.front());
		this->line.pop_front();
		this->PutAside(this->writing->what);
		std::vector<fs::path> older;
		for (const std::string &f : this->writing->what.older) older.push_back(this->PathOf(f));
		this->writing->thread = std::thread([w = this->writing.get(), path = this->PathOf(this->writing->what.file), aside = this->PathOf(this->writing->what.aside), older, folder = this->setup.saves, parallel = this->setup.parallel] { // throws: no, only when the computer has no room for one more thread, as with memory.
			if (!w->what.aside.empty()) {
				std::error_code error;
				if (!CopyAs(path, aside, w->what.aside_name, w->problem)) { w->what.game = nullptr; w->over = true; return; } // Better not saved than another game lost.
				w->problem.clear();
				fs::copy_file(Players(path), Players(aside), fs::copy_options::overwrite_existing, error);
				WriteWorld(aside, w->what.aside_world, true, false, w->what.aside_began);
				for (const fs::path &p : older) { fs::remove(p, error); fs::remove(OlderSave(p), error); fs::remove(Players(p), error); fs::remove(Worlds(p), error); }
			}
			SaveCard card;
			card.name = w->what.name;
			card.saved = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
			card.picture = std::move(w->what.picture);
			if (WriteSave(path, Pack(*w->what.game, std::move(card), w->what.company, parallel), w->problem)) {
				w->problem.clear();
				const fs::path book = Players(path), fresh = With(book, ".new");
				std::error_code error;
				{
					std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
					out.put(char(w->what.company));
					out.write(reinterpret_cast<const char *>(w->what.book.data()), std::streamsize(w->what.book.size()));
				}
				fs::rename(fresh, book, error);
				WriteWorld(path, w->what.world, false, w->what.idle, w->what.began);
			} else if (w->problem.empty()) w->problem = "The game could not be saved.";
			w->what.game = nullptr;
			w->found = ReadAll(folder);
			w->listed = true;
			w->over = true;
		});
	}

	for (auto d = this->dropped.begin(); d != this->dropped.end();) if (!(*d)->thread.joinable() || (*d)->over) { if ((*d)->thread.joinable()) (*d)->thread.join(); d = this->dropped.erase(d); } else ++d;
	/* A world begins when the last one has let go of its add-ons, and when the file that it may come from is there. */
	if (this->job && !this->job->begun && this->dropped.empty() && !this->writing && this->line.empty()) {
		Job &j = *this->job;
		j.begun = true;
		std::vector<fs::path> paths;
		for (const std::string &f : j.files) paths.push_back(this->PathOf(f));
		j.thread = std::thread([&j, paths, parallel = this->setup.parallel] { // throws: no, only when the computer has no room for one more thread, as with memory.
			const MapProgress go = [&j](const char *step, double done) { j.step = step; j.done = int(done * 1000); return !j.stop; };
			for (size_t i = 0; i < paths.size() && !j.world && !j.stop; i++) for (const bool old : {false, true}) {
				std::vector<uint8_t> bytes;
				std::string problem;
				if (j.world || j.stop) break;
				if (ReadSave(old ? OlderSave(paths[i]) : paths[i], bytes, problem)) j.world = Unpack(bytes, parallel, problem, go);
				if (!j.world) { if (j.problem.empty()) j.problem = problem; continue; }
				j.file = j.files[i];
				if (i == 0 && !old) j.problem.clear(); else j.problem += " Here is an older one instead.";
				SaveCard card;
				if (std::ifstream in(Players(paths[i]), std::ios::binary); in) {
					std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), {});
					if (!b.empty()) { j.company = b[0]; j.book.assign(b.begin() + 1, b.end()); }
				} else if (ReadCard(bytes, card, problem) && !card.company.empty()) for (const auto &[id, c] : j.world->Money()->companies) if (c.name == card.company) { j.company = id; break; }
				if (j.world->Money() && j.company && !j.world->Money()->companies.contains(j.company)) j.company = 1;
			}
			if (!j.world && !j.stop && (j.files.empty() || j.first)) {
				std::vector<AddOnProblem> wrong;
				if (!UseAddOns(j.fresh.addons, wrong)) j.problem = wrong.empty() ? "These add-ons don't work together." : wrong[0].text;
				else {
					NewGame game;
					if (j.fresh.make) game = j.fresh.make(parallel);
					else if (j.first) game = TheFirstGame(parallel);
					else {
						if (j.problem = j.fresh.map.Problem(); j.problem.empty()) game.map = MapPlan::Make(j.fresh.map, parallel, go);
						game.settings = j.fresh.settings; game.towns = j.fresh.towns;
						game.settings[Setting::FirstYear] = j.fresh.map.first_year;
					}
					if (game.map && !j.stop) j.world = std::make_unique<World>(game, parallel);
					if (j.world && j.fresh.then) {
						j.problem = j.fresh.then(*j.world, parallel);
						j.world->Do({1, Settle{}}, parallel); // Nobody undoes what was there from the beginning.
						j.world->changed.clear();
					}
				}
			}
			if (j.first && j.world) j.frozen = j.world->Freeze(); // It will lie behind the menu.
			j.over = true;
		});
	}
	if (this->job && this->job->over) this->Arrived();
}

void GameLoop::Arrived()
{
	this->job->thread.join();
	std::unique_ptr<Job> j = std::move(this->job);
	if (!j->world && !j->again && this->Now() && (!Goods().used.empty() || !j->fresh.addons.empty() || std::any_of(this->saves.begin(), this->saves.end(), [&](const SavedGame &s) { return !j->files.empty() && s.file == j->files[0] && !s.card.add_ons.empty(); }))) {
		/* Other add-ons, perhaps. Then the world of now has to go first. It is saved. */
		auto next = std::make_unique<Job>();
		next->kind = j->kind; next->files = j->files; next->fresh = j->fresh; next->again = true;
		const bool go = this->enter;
		this->together.End();
		this->EndShow();
		this->Begin(std::move(next), go);
		return;
	}
	if (!j->world) {
		this->Tell(j->problem.empty() ? "The world could not be made." : j->problem, false);
		this->enter = false;
		this->menu = true;
		return; // Without any world Update takes the newest one that is whole.
	}
	if (!j->problem.empty()) this->Tell(j->problem, false);
	if (this->Own() && this->Touched()) this->SaveAs("", "", false); // Nobody loses a game by a wrong click.
	this->together.Begin(std::move(j->world), j->company, j->book);
	this->EndShow();
	if (j->frozen && !this->enter && this->may_show) {
		this->show = std::make_unique<Show>();
		this->show->from = std::move(j->frozen);
		this->show->thread = std::thread([s = this->show.get(), parallel = this->setup.parallel] { s->world = Thaw(*s->from, parallel); s->from = nullptr; s->over = true; }); // throws: no, as with a world on its way.
	}
	this->was = this->together.Is();
	this->begun = this->enter;
	this->menu = !this->enter;
	this->enter = false;
	this->Clean(j->file);
	this->world.clear();
	this->played = false; this->branched = 0;
	this->lesson = j->fresh.lesson;
	if (j->fresh.opens != Window::None) this->Open(j->fresh.opens);
	for (const SavedGame &s : this->saves) if (!j->file.empty() && s.file == j->file) {
		this->played = !s.idle;
		this->world = s.world; this->branched = s.began;
		/* From an older save it goes another way. That is a world of its own from now on, so that neither way counts as the newer one of the other. */
		for (const SavedGame &o : this->saves) if (!s.world.empty() && o.world == s.world && o.problem.empty() && o.card.ticks > s.card.ticks) { this->world.clear(); this->branched = s.card.ticks; }
	}
	if (this->world.empty()) this->world = NewId();
	if (!this->menu) this->Tell(j->file.empty() ? "A new world. Have a good time." : "The game is loaded.", true);
}

/* ---------------------------------------------------------------- What the player does */

void GameLoop::Start() { this->menu = true; this->Newest(); }
void GameLoop::Start(NewWorld world) { this->New(std::move(world)); }

void GameLoop::Continue()
{
	if (this->job && !this->Now()) { this->enter = true; return; } // It is on its way already.
	const std::string newest = this->NewestFile();
	if (this->Own() && !this->Touched() && (newest.empty() || this->from == newest)) { this->Back(); return; }
	if (newest.empty()) { if (this->Own()) this->Back(); else this->Tell("There is no saved game yet.", false); return; }
	this->Load(newest);
}
void GameLoop::Back()
{
	if (!this->Now()) return;
	if (this->job) { this->Drop(); this->enter = false; }
	this->menu = false;
	this->begun = true;
}
void GameLoop::ToMenu() { this->menu = true; }
void GameLoop::Escape() { if (!this->menu) this->ToMenu(); else if (this->begun) this->Back(); }

void GameLoop::New(NewWorld world)
{
	auto j = std::make_unique<Job>();
	j->kind = Busy::Making;
	j->fresh = std::move(world);
	this->Begin(std::move(j), true);
}
void GameLoop::Load(const std::string &file)
{
	if (!this->Has(file)) { this->Tell("This saved game is gone.", false); return; }
	if (this->Own() && this->from == file && !this->Touched()) { this->Back(); this->Tell("The game is loaded.", true); return; }
	auto j = std::make_unique<Job>();
	j->files = {file};
	this->Begin(std::move(j), true);
}

/** Together calls this inside Save, before another world comes, and every ten minutes. */
void GameLoop::Keep(std::shared_ptr<const Frozen> game, std::vector<uint8_t> book)
{
	this->kept = true;
	const bool by_itself = this->file_next.empty();
	if (by_itself && !this->Touched()) return; // It is on the disk already, or nobody has played in it.
	Write w;
	w.game = std::move(game); w.book = std::move(book); w.company = this->together.Company(); w.file = this->file_next; w.name = this->name_next; w.tell = this->tell_next; w.world = this->world; w.idle = !this->played; w.began = this->branched;
	if (by_itself) {
		if (!this->slot) {
			/* Go on after the newest one of the last evening. The list has the newest first. */
			for (const SavedGame &s : this->saves) if (!this->slot) for (int k = 1; k <= MOST_SLOTS; k++) if (s.file == std::string(AUTOSAVE) + "-" + std::to_string(k)) this->slot = k;
		}
		this->slot = this->slot % this->slots + 1;
		w.file = std::string(AUTOSAVE) + "-" + std::to_string(this->slot);
		w.name = "Autosave " + std::to_string(this->slot);
	}
	if (this->setup.picture) w.picture = this->setup.picture();
	this->Clean(w.file);
	/* Of two that wait for the same file only the last one counts. */
	std::erase_if(this->line, [&](const Write &old) { return old.file == w.file; });
	this->line.push_back(std::move(w));
}
/** The files of the game itself go round: each one is written over again and again. When the newest game of another world lies there, that gets a file of its own first. */
void GameLoop::PutAside(Write &w) const
{
	if (w.file != QUICK && w.file != LAST && !w.file.starts_with(AUTOSAVE)) return;
	const auto there = std::find_if(this->saves.begin(), this->saves.end(), [&](const SavedGame &s) { return s.file == w.file; });
	if (there == this->saves.end() || !there->problem.empty() || there->idle) return; // Nothing is lost with a world that was only looked at.
	if (there->began && there->card.ticks < there->began + SHORTER_BY) return;
	auto alike = [](const SaveCard &a, const SaveCard &b) { return a.company == b.company && a.width == b.width && a.depth == b.depth && a.climate == b.climate; };
	auto same = [&](const SavedGame &a, const SavedGame &b) { return a.world.empty() || b.world.empty() ? alike(a.card, b.card) : a.world == b.world; };
	if (there->world.empty()) {
		/* From before the game knew its worlds. */
		const auto c = w.game->economy.companies.find(w.company);
		if (c != w.game->economy.companies.end() && c->second.name == there->card.company && there->card.ticks <= w.game->tick) return;
	} else if (there->world == w.world) return;
	for (const SavedGame &s : this->saves) if (&s != &*there && s.problem.empty() && same(s, *there)) {
		if (s.card.ticks >= there->card.ticks) return; // Another one of that world is as new.
		if (s.put_aside && !s.world.empty() && s.world == there->world) w.older.push_back(s.file);
	}
	const std::string called = (there->card.company.empty() ? std::string("Last game") : "Last game of " + there->card.company) + ", " + TextOf(DateOf(there->card.day));
	w.aside_world = there->world; w.aside_began = there->began;
	w.aside_name = called;
	for (int k = 2; this->Known(w.aside_name); k++) w.aside_name = called + " (" + std::to_string(k) + ")";
	w.aside = this->FreeFile(w.aside_name);
}
bool GameLoop::SaveAs(const std::string &file, const std::string &name, bool tell)
{
	this->file_next = file; this->name_next = name; this->tell_next = tell;
	this->kept = false;
	this->together.Save();
	this->file_next.clear(); this->name_next.clear(); this->tell_next = false;
	return this->kept;
}
std::string GameLoop::Called() const
{
	const World *w = this->Now();
	if (!w || !w->Money()) return "";
	const auto c = w->Money()->companies.find(this->together.Company());
	return (c != w->Money()->companies.end() && !c->second.name.empty() ? c->second.name + ", " : "") + TextOf(w->Money()->Today());
}
void GameLoop::Save(const std::string &name)
{
	if (this->together.Is() == Together::Role::Guest) { this->Tell("This game belongs to somebody else. Its host saves it.", false); return; }
	const World *w = this->Now();
	if (!w || !w->Money()) { this->Tell("There is nothing to save.", false); return; }
	std::string called = name;
	if (name.empty()) {
		/* Twice on one day of the game: two games. */
		called = this->Called();
		for (int k = 2; this->Known(called); k++) called = this->Called() + " (" + std::to_string(k) + ")";
	} else if (this->Known(name)) { this->Tell("There is a saved game with this name already. Choose another name, or save over that one.", false); return; }
	const std::string file = this->FreeFile(called);
	if (file.empty()) { this->Tell("Give it a name with letters.", false); return; }
	if (!this->SaveAs(file, called, true)) this->Tell("This world can't be saved.", false);
}
void GameLoop::QuickSave()
{
	if (!this->Own()) { this->Save("-"); return; } // Says why not.
	if (!this->SaveAs(QUICK, "Quick save", true)) this->Tell("This world can't be saved.", false);
}
void GameLoop::QuickLoad() { if (this->Has(QUICK)) this->Load(QUICK); else this->Tell("There is no quick save yet.", false); }

/** Why this file must be left alone for a moment. */
std::string GameLoop::InUse(const std::string &file) const
{
	if ((this->writing && this->writing->what.file == file) || std::any_of(this->line.begin(), this->line.end(), [&](const Write &w) { return w.file == file; })) return "This game is just being saved.";
	if (this->job && std::find(this->job->files.begin(), this->job->files.end(), file) != this->job->files.end()) return "This game is just being loaded.";
	return "";
}

void GameLoop::Rename(const std::string &file, const std::string &name)
{
	if (const std::string why = this->InUse(file); !why.empty()) { this->Tell(why, false); return; }
	const auto old = std::find_if(this->saves.begin(), this->saves.end(), [&](const SavedGame &s) { return s.file == file; });
	if (old == this->saves.end()) { this->Tell("This saved game is gone.", false); return; }
	if (old->card.name == name) return;
	if (this->Known(name, file)) { this->Tell("There is a saved game with this name already. Choose another name.", false); return; }
	const std::string next = this->FreeFile(name);
	if (next.empty()) { this->Tell("Give it a name with letters.", false); return; }
	const fs::path path = this->PathOf(file), to = this->PathOf(next);
	std::string problem;
	std::error_code error;
	if (!CopyAs(path, to, name, problem)) { this->Tell(problem, false); return; }
	if (to != path) {
		fs::rename(Players(path), Players(to), error);
		fs::rename(OlderSave(path), OlderSave(to), error);
		fs::remove(Worlds(path), error);
		fs::remove(path, error);
	}
	if (!old->world.empty()) WriteWorld(to, old->world, false, false, old->began); // From now on it is the player's.
	if (this->from == file) this->from = next;
	this->Read();
}

void GameLoop::Over(const std::string &file)
{
	const auto s = std::find_if(this->saves.begin(), this->saves.end(), [&](const SavedGame &x) { return x.file == file; });
	if (!this->Own() || s == this->saves.end()) { this->Save("-"); return; } // Says why not.
	if (!this->SaveAs(file, std::string(s->card.name), true)) this->Tell("This world can't be saved.", false);
}

void GameLoop::Likes(const Taste &taste) { this->together.save_every = taste.save_every; this->slots = std::clamp(taste.save_slots, 1, MOST_SLOTS); }

void GameLoop::Remove(const std::string &file)
{
	if (const std::string why = this->InUse(file); !why.empty()) { this->Tell(why, false); return; }
	if (!this->Has(file)) return;
	const fs::path path = this->PathOf(file);
	std::error_code error;
	fs::remove(path, error);
	if (error) { this->Tell("This file can't be deleted.", false); return; }
	fs::remove(OlderSave(path), error);
	fs::remove(Players(path), error);
	fs::remove(Worlds(path), error);
	if (this->from == file) { this->from.clear(); this->changed = true; }
	this->Read();
}

void GameLoop::Cancel()
{
	if (this->together.Is() == Together::Role::Joining) { this->together.Leave(); this->asked = false; }
	if (this->job && this->Now()) { this->Drop(); this->enter = false; }
	else if (this->job && this->enter) { this->enter = false; this->menu = true; if (this->job->kind == Busy::Making) this->Drop(); }
}

void GameLoop::Host()
{
	if (const std::string no = this->together.Open(); !no.empty()) { this->Tell(no, false); return; }
	this->Tell("Others can come in now.", true);
	this->Open(Window::Players);
}
void GameLoop::Join(const std::string &address)
{
	this->Drop();
	this->enter = false;
	this->asked = false;
	if (const std::string no = this->together.Join(address); !no.empty()) this->Tell(no, false);
}
void GameLoop::Leave() { if (this->together.Is() == Together::Role::Guest) { this->together.Leave(); this->menu = true; this->begun = false; } }

void GameLoop::Quit()
{
	this->Drop();
	this->enter = false;
	if (!this->failed && this->Own() && this->Touched()) this->SaveAs(LAST, "Last game", false);
	if (this->together.Is() == Together::Role::Guest || this->together.Is() == Together::Role::Joining) this->together.Leave();
	this->together.Shut();
	this->closing = true;
	this->Work();
}

Together::Answer GameLoop::Do(const Command &command)
{
	Together::Answer a = this->together.Do(command);
	if (!a.sent && a.result.ok) this->changed = this->played = true;
	return a;
}

/* ---------------------------------------------------------------- Each frame */

bool GameLoop::Still() const { return this->closing || (this->together.Is() != Together::Role::Open && this->together.Is() != Together::Role::Guest && (this->menu || (this->job && this->enter))); }

/** All land in which two worlds on the same map differ. */
static std::vector<int> Between(const World &a, const World &b)
{
	std::vector<int> out;
	const auto was = a.land.Edited(), is = b.land.Edited();
	for (auto i = was.begin(), k = is.begin(); i != was.end() || k != is.end();) {
		if (k == is.end() || (i != was.end() && i->first < k->first)) out.push_back(i++->first);
		else if (i == was.end() || k->first < i->first) out.push_back(k++->first);
		else { if (i->second != k->second) out.push_back(i->first); ++i; ++k; }
	}
	return out;
}

void GameLoop::Play(double seconds)
{
	if (this->last && this->last->over && this->last_for <= 0) this->last = nullptr;
	else if (this->last && this->last_for > 0 && (this->last_for -= seconds) <= 0) {
		this->last->over = false;
		this->last->thread.join();
		this->last->thread = std::thread([s = this->last.get()] { s->world = nullptr; s->over = true; }); // throws: no, as with a world on its way.
	}
	if (this->Turns()) {
		if (!this->shown && !this->show->world) { this->show = nullptr; return; }
		const std::vector<int> tiles = Between(*this->show->world, *this->Now());
		this->shown = !this->shown;
		this->shown_steps = 0; this->owed = 0;
		if (this->turned) this->turned(tiles);
		if (!this->shown) { this->last = std::move(this->show); this->last_for = 10; }
	}
	if (!this->shown) { if (this->show && this->show->over && !this->Wants()) this->show = nullptr; return; }
	for (this->owed += std::min(seconds, 0.25); this->owed > World::STEP * 0.999 && this->shown_steps < SHOW_STEPS; this->owed -= World::STEP, this->shown_steps++) this->show->world->Step(&this->setup.parallel);
}

void GameLoop::Update(double seconds)
{
	this->Play(seconds);
	this->Work();
	this->together.hold = this->Still();
	this->together.Update(seconds);
	const Together::Role role = this->together.Is();
	if (role == Together::Role::Open) this->changed = this->played = true; // Others do things too.
	if (role != this->was) {
		if (role == Together::Role::Guest) { this->menu = false; this->begun = true; this->from.clear(); this->Tell("Welcome.", true); }
		if (this->was == Together::Role::Guest && (role == Together::Role::Alone || role == Together::Role::Open)) { this->from.clear(); this->changed = this->played = true; this->world = NewId(); this->branched = 0; } // Goes on alone with a world that is nowhere on this computer.
		if (this->was == Together::Role::Guest && role == Together::Role::Nothing) { this->menu = true; this->begun = false; }
		if (this->was == Together::Role::Joining && (role == Together::Role::Alone || role == Together::Role::Nothing)) this->asked = false;
		this->was = role;
	}
	if (this->together.NeedsPassword()) { if (!this->asked) this->Open(Window::Play); this->asked = true; } else this->asked = false;
	/* The host has gone or the line is broken: that window has the ways on. */
	if (this->together.Ended()) { if (!this->ended) this->Open(Window::Play); this->ended = true; } else this->ended = false;
	/* After somebody else's game, and when nothing else could be loaded. */
	if (role == Together::Role::Nothing && !this->Now() && !this->job && !this->closing) { this->menu = true; this->Newest(); }
}

GameLoop::State GameLoop::Is() const
{
	State s;
	s.saving = this->writing || !this->line.empty();
	if (this->closing) { s.busy = Busy::Leaving; s.text = "Saving the game"; }
	else if (this->job) {
		s.busy = this->job->kind;
		s.text = s.busy == Busy::Making ? "Making the world" : "Loading the game";
		if (const std::string step = this->job->step.load(); !step.empty()) s.text += ": " + step;
		if (const int done = this->job->done; done >= 0) s.done = done / 1000.0;
		s.covers = !this->Now() || this->enter;
	} else if (this->together.Is() == Together::Role::Joining) {
		s.busy = Busy::Joining;
		s.text = this->together.Status(); s.done = this->together.Progress();
		s.covers = !this->Now();
	}
	return s;
}

GameLoop::Menu GameLoop::Offers() const
{
	Menu m;
	const std::string newest = this->NewestFile();
	m.guest = this->together.Is() == Together::Role::Guest;
	m.can_continue = !newest.empty() || this->Own() || (this->job && !this->Now());
	m.at_once = this->Own() && !this->Touched() && (newest.empty() || newest == this->from);
	for (const SavedGame &s : this->saves) if (s.file == newest) { m.newest = s.card.name; m.company = s.card.company; m.day = s.card.day; }
	if (m.newest.empty()) m.newest = newest;
	m.can_go_back = this->begun && this->Now();
	m.can_save = this->Own();
	return m;
}

} // namespace rvui
