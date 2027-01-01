// Riverfold: a server without a picture.
#include "rvserver/server.h"
#include "rvui/loop.h"
#include "rvui/shelf.h"
#include "rvui/sheet.h"
#include "rvui/typed.h"
#include "rv/addon_files.h"
#include "rv/paths.h"
#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>

namespace rvserver {

using namespace rv;
using rvui::Voice;
namespace on = rv::online;
namespace fs = std::filesystem;

namespace {

constexpr size_t MOST_LOG = 50u << 20;     ///< Bytes of the file.
constexpr size_t MOST_KEPT = 1u << 20;     ///< Bytes that wait for the screen.
constexpr const char *AUTOSAVE = "autosave-";
static constexpr int MANAGER_FILES = 20; ///< So many saved games may managers in the game make while the server runs.

std::string Joined(const std::vector<std::string> &words, size_t from) { std::string s; for (size_t i = from; i < words.size(); i++) s += (i > from ? " " : "") + words[i]; return s; }
bool IsNumber(const std::string &text) { return !text.empty() && text.size() < 10 && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; }); }
std::string Many(int64_t n, const char *one, const char *more) { return std::to_string(n) + " " + (n == 1 ? one : more); }
std::string TimeOfDay()
{
	const std::time_t now = std::time(nullptr);
	std::tm t{};
#ifdef _WIN32
	localtime_s(&t, &now);
#else
	localtime_r(&now, &t);
#endif
	auto two = [](int n) { return std::string(n < 10 ? "0" : "") + std::to_string(n); };
	return two(t.tm_hour) + ":" + two(t.tm_min) + ":" + two(t.tm_sec);
}
/** Somebody may type a password behind the word. It goes nowhere. */
std::string Shown(const std::string &line)
{
	const std::vector<std::string> w = rvui::Console::Words(line);
	return w.size() > 1 && rvui::Lower(w[0]) == "password" && !(w.size() == 2 || (w.size() == 3 && rvui::Lower(w[2]) == "none")) ? "password ..." : line;
}
/** What happens gets the time. An answer to somebody who types does not. */
bool Happens(Voice v) { return v == Voice::Game || v == Voice::Good || v == Voice::Fault || v == Voice::Chat; }

} // namespace

const std::vector<Server::Word> &Server::Words()
{
	static const std::vector<Word> all{
		{"status", "status", "How the server is doing"},
		{"players", "players", "Who plays: number, name, company, address and delay"},
		{"say", "say Good evening", "Says something to everybody"},
		{"tell", "tell anna Welcome back", "Says something to one player"},
		{"watch", "watch anna", "Takes a player out of a company, to watch"},
		{"move", "move anna 2, or move anna \"Evening Lines\"", "Lets a player work for a company"},
		{"remove", "remove anna, or remove anna because of the noise", "Sends a player away, who may come back"},
		{"ban", "ban anna", "Sends a player away, and lets nobody in from that address any more"},
		{"bans", "bans", "The addresses that may not come in"},
		{"allow", "allow 192.168.1.20, or allow 1", "Lets an address in again, or a number of bans"},
		{"invite", "invite 203.0.113.5, or invite name.example:28470", "One word for players: where this server is, and how to know that it is this one"},
		{"pause", "pause", "Time stands still"},
		{"resume", "resume", "Time goes on"},
		{"speed", "speed 200", "How fast time goes, in per cent: 25 to 1000"},
		{"set", "set Interest 4%", "Changes a rule of this world. \"settings\" shows them"},
		{"close", "close 3", "Closes a company. Its property goes away"},
		{"rival", "rival", "Starts a company of the computer"},
		{"history", "history", "Who did what: the last 20"},
		{"save", "save, or save Friday evening", "Saves now, also under a name of its own"},
		{"saves", "saves", "The saved games"},
		{"open", "open \"Friday evening\"", "Saves this world, and opens another one"},
		{"new", "new, or new 1926", "Saves this world, and begins a new one with the choices in server.txt. With the number of a world"},
		{"password", "password game, password managers or password control", "Asks for a password: to come in, to look after the game from within, or to control the server from outside. With none behind it: no password"},
		{"control", "control", "Whether the server can be controlled from outside, and from where"},
		{"log", "log on or log off", "Everything that is told also goes to log.txt"},
		{"stop", "stop", "Saves, says goodbye, and ends the server"},
	};
	return all;
}
/** Words of the game's own console that need no picture. */
static bool WithoutPicture(const std::string &word)
{
	for (const char *w : {"version", "addons", "describe", "day", "map", "settings", "companies", "find", "notes"}) if (word == w) return true;
	return false;
}

/* ---------------------------------------------------------------- Beginning */

Server::Server(fs::path folder, Plan plan, std::string version, Parallel parallel)
	: folder(std::move(folder)), plan(std::move(plan)), version(std::move(version)), parallel(parallel), keeper(parallel)
{
	this->console.version = "Riverfold server, " + this->version;
	this->console.logs = true;
	this->desk.typed = [this](const std::string &line) { this->Type(line, false); };
	this->desk.note = [this](const std::string &text) { this->Tell(Voice::Game, text); };
}
Server::~Server()
{
	this->desk.End();
	for (auto &[thread, done] : this->works) thread.join();
	this->host = nullptr;
}

on::Aside Server::Aside()
{
	return [this](SafeFunction<void()> work) {
		auto done = std::make_shared<std::atomic<bool>>(false);
		this->works.emplace_back(std::thread([work = std::move(work), done] { work(); *done = true; }), done);
	};
}

fs::path Server::PathOf(const std::string &file) const { return this->folder / "saves" / PathOfText(file + rvui::GameLoop::END); }

std::vector<Saved> Server::Saves() const
{
	std::vector<Saved> out;
	std::map<std::string, fs::file_time_type> written; // A card knows only the second.
	std::error_code error;
	for (fs::directory_iterator i(this->folder / "saves", error), end; !error && i != end; i.increment(error)) {
		if (i->path().extension() != rvui::GameLoop::END) continue;
		Saved s;
		s.file = NameOfPath(i->path().stem());
		if (s.file.empty()) continue;
		if (!ReadCard(i->path(), s.card, s.problem) && s.problem.empty()) s.problem = "This file cannot be read.";
		written[s.file] = fs::last_write_time(i->path(), error);
		out.push_back(std::move(s));
	}
	std::sort(out.begin(), out.end(), [&](const Saved &a, const Saved &b) { return a.problem.empty() != b.problem.empty() ? a.problem.empty() : a.card.saved != b.card.saved ? a.card.saved > b.card.saved : written[a.file] != written[b.file] ? written[a.file] > written[b.file] : a.file < b.file; });
	return out;
}

std::unique_ptr<World> Server::Load(const std::string &file, std::vector<uint8_t> &book, std::string &problem)
{
	const fs::path path = this->PathOf(file);
	for (const bool old : {false, true}) {
		std::vector<uint8_t> bytes;
		std::string wrong;
		std::unique_ptr<World> w;
		if (ReadSave(old ? OlderSave(path) : path, bytes, wrong)) w = Unpack(bytes, this->parallel, wrong);
		if (!w) { if (problem.empty()) problem = wrong; continue; }
		if (old) this->Wrong(problem + " The save before it is opened instead.");
		problem.clear();
		fs::path players = path;
		players += ".players";
		if (std::ifstream in(players, std::ios::binary); in) { const std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), {}); if (!b.empty()) book.assign(b.begin() + 1, b.end()); }
		return w;
	}
	if (problem.empty()) problem = "This saved game cannot be opened.";
	return nullptr;
}

/** The add-ons of a new world. Only while there is no other world. */
std::string Server::UseWorldAddOns()
{
	std::vector<std::string> problems;
	const rvui::Shelf disk = rvui::ReadShelf({{this->folder / "addons"}, {}, {}}, problems);
	for (const std::string &p : problems) this->Wrong(p);
	Preset wanted;
	for (const std::string &key : this->plan.addons) wanted.items.push_back({key, 1, {}});
	std::vector<std::string> missing;
	const std::vector<UsedAddOn> used = Gather(wanted, disk.addons, missing);
	if (!missing.empty()) return missing[0];
	std::vector<AddOnProblem> wrong;
	if (!UseAddOns(used, wrong)) return wrong.empty() ? "These add-ons do not work together." : wrong[0].text;
	return "";
}

/** Also beside a world that runs, on another thread: so it only reads. */
std::unique_ptr<World> Server::Make(std::string &problem)
{
	NewGame game;
	MapChoices map = this->plan.shelf.map;
	map.first_year = this->plan.shelf.settings[Setting::FirstYear];
	map.seed = this->plan.world;
	if (!map.seed) { const secret::Key k = secret::RandomKey(); map.seed = 1 + (uint32_t(k[0]) | uint32_t(k[1]) << 8 | uint32_t(k[2]) << 16 | uint32_t(k[3]) << 24) % 999999999; }
	if (problem = map.Problem(); !problem.empty()) return nullptr;
	game.map = MapPlan::Make(map, this->parallel);
	game.settings = this->plan.shelf.settings;
	game.towns = this->plan.shelf.towns;
	if (!game.map) { problem = "The world could not be made."; return nullptr; }
	auto w = std::make_unique<World>(game, this->parallel);
	/* Nobody plays here, so the company that every world begins with belongs to nobody. */
	w->Do({1, EconomyCommand{CloseCompany{1}}}, this->parallel);
	return w;
}

std::string Server::Begin()
{
	std::error_code error;
	fs::create_directories(this->folder / "saves", error);
	if (error) return "The folder for saved games cannot be made.";
	if (!ReadKeys(this->folder, this->keys)) return "The file \"passwords\" is damaged. Remove it, and choose new passwords.";
	secret::Key own;
	if (!OwnKey(this->folder, own)) return "The file \"computer key\" cannot be used. Remove it: then players are told once that this is another computer.";
	this->wire.Own(own);
	/* The door first: when another server has it, nothing needs to be loaded. */
	if (const std::string no = this->wire.Listen(uint16_t(this->plan.port)); !no.empty()) return "Port " + std::to_string(this->plan.port) + ": " + no;
	this->wire.Deaf();

	std::unique_ptr<World> world;
	std::vector<uint8_t> book;
	std::string problem;
	bool fresh = false;
	if (!this->plan.open.empty()) {
		std::string file;
		for (const Saved &s : this->Saves()) if (file.empty() && (s.file == this->plan.open || s.card.name == this->plan.open)) file = s.file;
		if (file.empty()) return "There is no saved game \"" + this->plan.open + "\" in the folder \"saves\".";
		world = this->Load(file, book, problem);
		if (!world) return problem;
		this->Tell(Voice::Game, "Opened \"" + this->plan.open + "\".");
	} else {
		const std::vector<Saved> saves = this->Saves();
		for (const Saved &s : saves) {
			problem = s.problem;
			book.clear();
			if (problem.empty()) world = this->Load(s.file, book, problem);
			if (world) { this->Tell(Voice::Game, "Opened \"" + s.card.name + "\", the newest saved game."); break; }
			this->Wrong(s.file + ": " + problem);
		}
		/* Never begin anew when there was a game: somebody may want to look what is wrong first. */
		if (!world && !saves.empty()) return "No saved game can be opened. Move the files in \"saves\" to another place for a new world.";
	}
	if (!world) {
		if (problem = this->UseWorldAddOns(); !problem.empty()) return problem;
		world = this->Make(problem);
		if (!world) return problem;
		fresh = true;
		this->Tell(Voice::Game, "Made a new world, number " + std::to_string(world->Map()->Choices().seed) + ".");
	}
	for (const Saved &s : this->Saves()) if (!this->slot && s.file.starts_with(AUTOSAVE) && IsNumber(Cut(s.file, std::string(AUTOSAVE).size()))) this->slot = int(NumberIn(Cut(s.file, std::string(AUTOSAVE).size())));
	this->Open(std::move(world), book);
	if (!this->wire.Port()) return "The port was taken by another program in the meantime.";
	if (fresh) this->host->Look({on::Manage::What::Save, 0, 0, "", {}});
	if (this->plan.control) this->OpenControl();
	this->RunFile("start.txt", nullptr);
	return "";
}

void Server::OpenControl()
{
	const std::string no = this->desk.Begin(uint16_t(this->plan.control_port), this->plan.control_everywhere, this->keys.control);
	if (no.empty()) this->Tell(Voice::Game, "Control from outside is open on port " + std::to_string(this->desk.Port()) + (this->plan.control_everywhere ? ", from every computer." : ", only from this computer."));
	else this->Wrong("Control from outside is closed. " + no);
}

void Server::Open(std::unique_ptr<World> world, const std::vector<uint8_t> &book)
{
	this->saved_at = world->tick; this->touched = false;
	this->host = std::make_unique<on::Host>(std::move(world), this->version, "", on::Host::Wires{[this](uint32_t line, std::vector<uint8_t> b) { this->wire.Send(line, std::move(b)); }, [this](uint32_t line) { this->wire.Close(line); }}, this->parallel, this->Aside());
	if (!book.empty() && !this->host->Recall(book)) this->Wrong("The file with the players of this game is damaged, or from an older version. Everybody comes in as somebody new.");
	this->host->Locks(this->keys.game, this->keys.managers);
	this->host->introduces = this->plan.introduces;
	on::HouseRules rules = this->host->Room().rules;
	rules.name = this->plan.name; rules.most_players = this->plan.players; rules.most_companies = this->plan.companies;
	rules.pause_below = this->plan.empty_pause ? 1 : 0; rules.again_in = this->plan.again_in; rules.keep_every = this->plan.save_every;
	this->host->Look({on::Manage::What::Rules, 0, 0, "", rules});
	this->host->on_keep = [this](std::shared_ptr<const Frozen> game, std::vector<uint8_t> b) { this->Keep(std::move(game), std::move(b)); };
	this->host->on_chat = [this](const on::Chat &c) { this->Tell(c.to == on::Chat::To::Notice ? Voice::Game : Voice::Chat, c.to == on::Chat::To::Notice ? c.text : c.name + ": " + c.text); };
	this->host->on_done = [this](const Command &, const Result &r, uint32_t) { this->touched |= r.ok; };
	if (this->plan.managers_type) this->host->on_line = [this](uint8_t player, const std::string &line) { this->orders.push_back({player, line}); };
	this->host->on_note = [this](const std::string &text) { this->Tell(Voice::Game, text); };
	this->orders.clear();
	this->host->make_again = [this]() -> std::unique_ptr<World> { std::string problem; return this->Make(problem); };
	this->host->on_old_world = [this] {
		/* A new world takes the place of this one. The saves by itself go round, so the old one gets a file of its own. */
		if (this->stopping || !this->host || (!this->touched && this->host->Now().tick == this->saved_at)) return;
		const World &w = this->host->Now();
		std::string who = this->plan.name;
		for (auto &[id, c] : w.Money()->companies) if (!c.computer) { who = c.name; break; }
		this->save_name = "Last day of " + who + ", " + rvui::Date(w.Money()->clock.calendar);
		this->save_file = rvui::GameLoop::FileFor(this->save_name);
		std::error_code error;
		for (int k = 2; fs::exists(this->PathOf(this->save_file), error); k++) this->save_file = rvui::GameLoop::FileFor(this->save_name + " " + std::to_string(k));
		if (auto game = w.Freeze()) this->Keep(std::move(game), this->host->Book());
	};
	this->host->on_new_world = [this] {
		this->touched = true;
		this->Stock();
		this->Tell(Voice::Game, "A new world, number " + std::to_string(this->host->Now().Map()->Choices().seed) + ".");
	};
	this->inside.clear();
	this->Stock();
	if (const std::string no = this->wire.Listen(uint16_t(this->plan.port)); !no.empty()) { this->Tell(Voice::Fault, no); return; }
	if (this->plan.home) {
		this->beacon = std::make_unique<on::Beacon>();
		if (const std::string no = this->beacon->Begin(this->wire.Port()); !no.empty()) { this->beacon = nullptr; this->Wrong("Computers at home do not see this server in their list: " + no + " Its address works."); }
	}
	const std::string own = on::OwnAddress();
	this->Tell(Voice::Good, "\"" + this->plan.name + "\" is open on port " + std::to_string(this->wire.Port()) + (own.empty() ? "" : ". At home its address is " + own + ":" + std::to_string(this->wire.Port())) + (this->keys.game.Closed() ? ". It has a password." : ". It has no password.") + (own.empty() ? "" : " For players from outside, type: invite, and the address that they can reach."));
}

/** Pictures and sounds of the add-ons, for guests who want them. */
void Server::Stock()
{
	this->goods = nullptr;
	if (rv::Goods().used.empty()) return;
	this->goods = std::make_shared<Goods>();
	this->Aside()([goods = this->goods, root = this->folder / "addons", used = rv::Goods().used] { std::vector<std::string> left; goods->files = StockOf(root, used, left); goods->ready = true; });
}

void Server::Shut(const std::string &text)
{
	if (!this->host) return;
	if (this->touched || this->host->Now().tick != this->saved_at) this->host->Look({on::Manage::What::Save, 0, 0, "", {}});
	this->host->Close(text);
	this->wire.Deaf();
	this->beacon = nullptr;
	for (auto &[thread, done] : this->works) thread.join();
	this->works.clear();
	this->goods = nullptr;
}

/** Another world, asked for by the owner. */
void Server::Change()
{
	const Next what = *this->next;
	this->next.reset();
	this->host->on_old_world = nullptr;
	this->Shut("The server opens another world. Come back in a moment.");
	this->keeper.Wait();
	if (this->trying) this->wire.Close(this->trying);
	this->trying = 0;
	this->host = nullptr;
	std::vector<uint8_t> book;
	std::string problem;
	std::unique_ptr<World> world;
	bool fresh = false;
	if (what.fresh) { if (problem = this->UseWorldAddOns(); problem.empty()) world = this->Make(problem); fresh = world != nullptr; }
	else world = this->Load(what.file, book, problem);
	if (!world) {
		this->Tell(Voice::Fault, problem + " The last world is opened again.");
		for (const Saved &s : this->Saves()) if (!world && s.problem.empty()) { book.clear(); problem.clear(); world = this->Load(s.file, book, problem); }
		if (!world) { this->Tell(Voice::Fault, "No world can be opened. The server stops."); this->over = true; return; }
	}
	this->Tell(Voice::Game, fresh ? "Made a new world, number " + std::to_string(world->Map()->Choices().seed) + "." : "The world is open.");
	this->Open(std::move(world), book);
	this->host->Look({on::Manage::What::Save, 0, 0, "", {}});
	this->touched = true; // Whatever comes next is saved, so that this is the newest world after the next start.
}

void Server::Keep(std::shared_ptr<const Frozen> game, std::vector<uint8_t> book)
{
	std::string file, name;
	file.swap(this->save_file); name.swap(this->save_name);
	const bool by_itself = file.empty();
	if (by_itself) {
		this->slot = this->slot % this->plan.keep + 1;
		file = AUTOSAVE + std::to_string(this->slot);
		name = "Autosave " + std::to_string(this->slot);
	}
	this->saved_at = game->tick; this->touched = false;
	this->keeper.Keep(this->PathOf(file), name, std::move(game), std::move(book), !by_itself);
}

/* ---------------------------------------------------------------- Going on */

void Server::Update(double seconds)
{
	if (this->over) return;
	if (this->next) { this->Change(); this->Flush(); return; }
	this->wire.Poll({
		[&](uint32_t line, std::string address) {
			if (line != this->trying) { this->host->Connected(line, std::move(address), this->wire.Bond(line)); return; }
			this->host->Tried(this->tried, true); this->wire.Close(line); this->trying = 0;
		},
		[&](uint32_t line, const uint8_t *bytes, size_t count) { this->host->Received(line, bytes, count); },
		[&](uint32_t line, std::string) { if (line != this->trying) { this->host->Gone(line); return; } this->host->Tried(this->tried, false); this->trying = 0; }});
	/* Who could go on when this server stops. One after the other, as Together does it. */
	if (!this->trying) for (const on::Heir &h : this->host->Leaves().list) if (!h.address.empty() && h.way == on::Heir::Way::Untried) { this->tried = h.player; this->trying = this->wire.Dial(h.address, std::string(h.mark.begin(), h.mark.end())); break; }
	/* Nothing has happened since the last save: then the next one is not needed. */
	if (this->host->on_keep && !this->touched && this->host->Now().tick == this->saved_at) {
		const auto keep = std::move(this->host->on_keep);
		this->host->on_keep = nullptr;
		this->host->Update(seconds);
		this->host->on_keep = std::move(keep);
	} else this->host->Update(seconds);
	this->host->Now().changed.clear();
	for (; !this->orders.empty(); this->orders.pop_front()) this->Obey(this->orders.front().first, this->orders.front().second);
	const World &w = this->host->Now();
	if (this->beacon) this->beacon->Update({this->plan.name, this->version, std::to_string(w.Map()->Choices().width) + " km, " + std::to_string(w.Money()->Today().year), int32_t(this->host->People().size()), this->plan.players, this->keys.game.Closed(), this->wire.Port(), ""});
	if (this->goods && this->goods->ready) { this->host->Give(std::move(this->goods->files)); this->goods = nullptr; }
	for (auto i = this->works.begin(); i != this->works.end();) if (*i->second) { i->first.join(); i = this->works.erase(i); } else ++i;
	for (const Keeper::Done &d : this->keeper.Fresh()) if (!d.problem.empty()) this->Tell(Voice::Fault, d.problem); else if (d.tell) this->Tell(Voice::Good, "Saved as \"" + d.name + "\".");

	std::set<uint8_t> now;
	std::vector<on::Person> came;
	for (const on::Person &p : this->host->People()) if (p.here) { now.insert(p.id); if (!this->inside.contains(p.id)) came.push_back(p); }
	this->inside = std::move(now);
	for (const on::Person &p : came) this->RunFile("joins.txt", &p);

	this->desk.Update(seconds);
	if ((this->looked += seconds) > 1) { this->looked = 0; this->console.Watch(w); }
	if (this->stopping) {
		this->Shut("The server stops. Thank you for playing.");
		this->keeper.Wait();
		for (const Keeper::Done &d : this->keeper.Fresh()) if (!d.problem.empty()) this->Tell(Voice::Fault, d.problem);
		this->host->on_old_world = nullptr;
		this->Tell(Voice::Good, "The world is saved. Goodbye.");
		this->over = true;
	}
	this->Flush();
}

void Server::Tell(Voice voice, const std::string &text) { this->console.Tell(voice, (Happens(voice) ? TimeOfDay() + "  " : "") + text); }

std::string Server::Flush()
{
	const std::string text = this->console.Fresh();
	if (text.empty()) return text;
	this->desk.Tell(text);
	if (this->screen.size() + text.size() < MOST_KEPT) this->screen += text;
	if (!this->plan.log || this->written > MOST_LOG) return text;
	if (!this->written) OwnFile(this->folder / "log.txt"); // The chat of the players is in it.
	std::ofstream out(this->folder / "log.txt", std::ios::binary | std::ios::app);
	if (!this->written) { out.seekp(0, std::ios::end); this->written = size_t(std::max<std::streamoff>(out.tellp(), 0)); }
	out << text;
	this->written += text.size();
	if (this->written > MOST_LOG) out << "This file is full. Move it away, and start the server again.\n";
	return text;
}
std::string Server::Fresh() { this->Flush(); std::string out; out.swap(this->screen); return out; }

/** Lines that run by themselves: at the start, and when somebody comes in. */
void Server::RunFile(const char *name, const on::Person *who)
{
	std::ifstream in(this->folder / name, std::ios::binary);
	if (!in) return;
	this->deep++;
	std::string line;
	for (int n = 0; n < 200 && std::getline(in, line); n++) {
		while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
		if (line.empty() || line[0] == '#') continue;
		if (who) {
			std::string called = who->name;
			std::erase(called, '"');
			for (const auto &[sign, text] : {std::pair<std::string, std::string>{"{player}", std::to_string(who->id)}, {"{name}", called}})
				for (size_t at = 0; (at = line.find(sign, at)) != std::string::npos; at += text.size()) line.replace(at, sign.size(), text);
		}
		this->Type(line);
	}
	this->deep--;
}

/* ---------------------------------------------------------------- What the owner types */

void Server::Type(const std::string &line, bool here)
{
	if (!this->asking.empty() && here && !this->deep) { this->Password(line); return; }
	const std::vector<std::string> words = rvui::Console::Words(line);
	if (words.empty()) return;
	this->console.Tell(Voice::Typed, "> " + Shown(line));
	if (!this->host) { this->Wrong("There is no world yet."); return; }
	if (this->Run(words, line, here && !this->deep)) return;
	const std::string word = rvui::Lower(words[0]);
	if (WithoutPicture(word)) { this->console.Run(this->host->Now(), rvui::Ask(), line); return; }
	this->Wrong("There is no command \"" + words[0] + "\". Type help to see them all.");
}

/** A line of a player with the password of the managers. The owner sees who typed it. */
void Server::Obey(uint8_t player, const std::string &line)
{
	std::string name;
	for (const on::Person &p : this->host->People()) if (p.id == player) name = p.name;
	const std::vector<std::string> words = rvui::Console::Words(line);
	if (name.empty() || words.empty()) return;
	const std::string word = rvui::Lower(words[0]);
	this->console.Tell(Voice::Typed, TimeOfDay() + "  " + name + " (" + std::to_string(player) + ") > " + Shown(line));
	this->Flush();
	bool never = false; // They would shut the owner out, or let somebody into a company of others.
	for (const char *w : {"password", "control", "log", "stop", "move"}) never |= word == w;
	this->asked = true;
	if (never) this->Wrong("This can only be done at the server itself.");
	else if (!this->Run(words, line, false)) {
		if (WithoutPicture(word)) this->console.Run(this->host->Now(), rvui::Ask(), line);
		else this->Wrong("There is no command \"" + words[0] + "\". Type server help to see them all.");
	}
	this->asked = false;
	const std::string said = this->Flush();
	if (this->host) this->host->Answer(player, said.empty() ? "Done." : Cut(said, 0, said.size() - 1));
}

const on::Person *Server::PlayerOf(const std::string &word)
{
	const std::string want = rvui::Lower(word);
	std::vector<const on::Person *> exact, begins;
	for (const on::Person &p : this->host->People()) {
		if (IsNumber(word) && p.id == NumberIn(word)) return &p;
		const std::string is = rvui::Lower(p.name);
		if (is == want) exact.push_back(&p); else if (!want.empty() && is.starts_with(want)) begins.push_back(&p);
	}
	const auto &fit = exact.empty() ? begins : exact;
	if (fit.size() == 1) return fit[0];
	this->Wrong(fit.empty() ? "There is no player \"" + word + "\". Type players to see them." : "More than one player is called like that. Use the number: type players.");
	return nullptr;
}
uint8_t Server::CompanyOf(const std::string &word)
{
	const std::string want = rvui::Lower(word);
	uint8_t found = 0;
	int many = 0;
	for (auto &[id, c] : this->host->Now().Money()->companies) {
		if (IsNumber(word) && id == NumberIn(word)) return id;
		const std::string is = rvui::Lower(c.name);
		if (is == want) return id;
		if (!want.empty() && is.starts_with(want)) { found = id; many++; }
	}
	if (many == 1) return found;
	this->Wrong(many ? "More than one company is called like that. Use the number: type companies." : "There is no company \"" + word + "\". Type companies to see them.");
	return 0;
}
bool Server::Look(const on::Manage &what, const std::string &done)
{
	std::string problem;
	const bool good = this->host->Look(what, &problem);
	if (good) { if (!done.empty()) this->Say(done); } else this->Wrong(problem.empty() ? "This is not possible." : problem);
	return good;
}

void Server::Password(const std::string &text)
{
	std::string which;
	which.swap(this->asking);
	if (text.empty()) { this->Say("Nothing has changed."); return; }
	Keys now = this->keys;
	if (const std::string no = SetKey(now, which, text); !no.empty()) { this->Wrong(no); return; }
	if (const std::string no = WriteKeys(this->folder, now); !no.empty()) { this->Wrong(no); return; }
	this->keys = now;
	if (this->host) this->host->Locks(now.game, now.managers);
	this->Say("The password is set.");
	if (which == "control" && this->plan.control) this->OpenControl(); // Who was in has to come in again.
}

/** A manager in the game may not fill the disk of the owner: a pause after each file, and not more than so many of them. @param file Its name, empty when it goes round. */
bool Server::MayWrite(const std::string &file)
{
	if (!this->asked) return true;
	const auto now = std::chrono::steady_clock::now();
	const int64_t left = this->wrote ? 60 - std::chrono::duration_cast<std::chrono::seconds>(now - *this->wrote).count() : 0;
	if (left > 0) { this->Wrong("The last one was just now. It can be done again in " + Many(left, "second", "seconds") + "."); return false; }
	const bool again = file == "open" || file == "new";
	if (!file.empty() && (again || !this->files.contains(file)) && int(this->files.size()) + this->worlds >= MANAGER_FILES) { this->Wrong("The managers have made " + std::to_string(MANAGER_FILES) + " saved games since the server started. More of them can only be made at the server itself."); return false; }
	if (again) this->worlds++; else if (!file.empty()) this->files.insert(file);
	this->wrote = now;
	return true;
}

bool Server::Run(const std::vector<std::string> &words, const std::string &, bool here)
{
	using What = on::Manage::What;
	const std::string word = rvui::Lower(words[0]), rest = Joined(words, 1), low = rvui::Lower(rest);
	const size_t more = words.size() - 1;
	const World &w = this->host->Now();
	const Economy &e = *w.Money();
	const Word *c = nullptr;
	for (const Word &x : Words()) if (word == x.word) c = &x;

	if (word == "help") {
		for (const Word &x : Words()) if (more && low == x.word) { this->Say(std::string(x.word) + ": " + x.help + "."); this->Say(std::string("Use it like this: ") + x.use); return true; }
		if (more) { if (WithoutPicture(low)) this->console.Run(w, rvui::Ask(), "help " + low); else this->Wrong("There is no command \"" + rest + "\"."); return true; }
		for (const Word &x : Words()) this->Say(std::string(x.word) + ": " + x.help);
		for (const rvui::Console::Command &x : rvui::Console::Commands()) if (WithoutPicture(x.word)) this->Say(std::string(x.word) + ": " + x.help);
		this->Say("A name with spaces stands between \" and \". A player or a company can also be meant by its number, or by the first letters of its name.");
		return true;
	}
	if (!c) return false;
	auto usage = [&] { this->Wrong(std::string("Use it like this: ") + c->use); return true; };

	if (word == "status") {
		const on::Table &room = this->host->Room();
		this->Say("\"" + this->plan.name + "\", port " + std::to_string(this->wire.Port()) + ", " + Many(int64_t(this->host->People().size()), "player", "players") + " of " + std::to_string(this->plan.players) + ", " + Many(int64_t(e.companies.size()), "company", "companies") + ".");
		this->Say(rvui::Date(e.clock.calendar) + " on the calendar. " + (room.pause_text.empty() ? "Time goes at " + std::to_string(room.speed) + "%." : "Time stands still: " + room.pause_text));
		this->Say(!this->touched && w.tick == this->saved_at ? "Everything is saved." : "The last save was " + Many(int64_t((w.tick - this->saved_at) / 1200), "minute", "minutes") + " ago, at normal speed.");
	} else if (word == "players") {
		for (const on::Person &p : this->host->People()) {
			const auto company = e.companies.find(p.company);
			this->Say(std::to_string(p.id) + ". " + p.name + ", " + (!p.here ? "still loading the world" : company == e.companies.end() ? "watching" : "for " + company->second.name) + (p.manager ? ", looks after the game" : "") + (this->asked ? "" : ", from " + this->host->AddressOf(p.id)) + ", " + std::to_string(p.delay) + " ms");
		}
		if (this->host->People().empty()) this->Say("Nobody plays now.");
	} else if (word == "say" || word == "tell") {
		on::Chat chat;
		if (more < (word == "say" ? 1u : 2u)) return usage();
		if (word == "tell") {
			const on::Person *p = this->PlayerOf(words[1]);
			if (!p) return true;
			chat.to = on::Chat::To::Player; chat.target = p->id;
			this->Say("To " + p->name + ": " + Joined(words, 2));
		}
		chat.text = Joined(words, word == "say" ? 1 : 2);
		this->host->Say(chat);
	} else if (word == "watch" || word == "remove" || word == "ban" || word == "move") {
		if (!more || (word == "move" && more < 2)) return usage();
		const on::Person *p = this->PlayerOf(words[1]);
		if (!p) return true;
		const uint8_t id = p->id;
		const std::string name = p->name, address = this->host->AddressOf(id);
		if (word == "watch") this->Look({What::OnlyWatch, id, 0, "", {}}, name + " watches now.");
		else if (word == "move") { if (const uint8_t to = this->CompanyOf(Joined(words, 2))) this->Look({What::Seat, id, to, "", {}}, ""); }
		else this->Look({word == "ban" ? What::Ban : What::Remove, id, 0, Joined(words, 2), {}}, word != "ban" ? "" : this->asked ? name + " may not come in any more. To change that: bans, and then allow with the number." : "Nobody comes in from " + address + " any more. To change that: allow " + address);
		if (word == "ban") this->banned[address] = name;
		this->touched = true;
	} else if (word == "bans") {
		size_t n = 0;
		const std::set<std::string> all = this->host->Banned();
		for (const std::string &a : all) {
			const auto name = this->banned.find(a);
			this->Say(std::to_string(++n) + ". " + (name != this->banned.end() ? name->second : this->asked ? "Somebody from before this server started" : "") + (this->asked ? "" : (name != this->banned.end() ? ", from " : "") + a));
		}
		if (all.empty()) this->Say("Everybody may come in.");
	} else if (word == "allow") {
		if (more != 1) return usage();
		std::string address = words[1], name = words[1];
		if (IsNumber(address)) { // As in bans.
			const std::set<std::string> all = this->host->Banned();
			const size_t n = size_t(NumberIn(address));
			if (!n || n > all.size()) { this->Wrong("There is no number " + address + ". Type bans to see them."); return true; }
			address = *std::next(all.begin(), ptrdiff_t(n - 1));
			const auto known = this->banned.find(address);
			name = known != this->banned.end() ? known->second : this->asked ? "Number " + words[1] : address;
		}
		if (this->Look({What::LiftBan, 0, 0, address, {}}, name + " may come in again.")) this->touched = true;
	} else if (word == "invite") {
		std::string at = more ? words[1] : on::OwnAddress(), host;
		uint16_t port = 0;
		if (more > 1 || !on::ReadAddress(at, host, port)) return usage();
		if (port == on::PORT && this->wire.Port() != on::PORT) at = (host.find(':') != std::string::npos ? "[" + host + "]" : host) + ":" + std::to_string(this->wire.Port());
		this->Say(on::Invitation(at, this->wire.Mark()) + "  (for " + at + (on::AtHome(at) ? ", only at home)" : ")"));
	} else if (word == "pause") this->Look({What::Pause, 0, 1, "", {}}, "Time stands still.");
	else if (word == "resume") this->Look({What::Pause, 0, 0, "", {}}, this->plan.empty_pause && this->host->People().empty() ? "Time goes on as soon as somebody plays." : "Time goes on.");
	else if (word == "speed") {
		std::string number = rest;
		if (!number.empty() && number.back() == '%') number.pop_back();
		if (!IsNumber(number) || NumberIn(number) < 25 || NumberIn(number) > 1000) return usage();
		this->Look({What::Speed, 0, int32_t(NumberIn(number)), "", {}}, "Time goes at " + number + "%.");
	} else if (word == "set") {
		if (more < 2) return usage();
		/* The name may have spaces without signs around it: the longest name that fits counts. */
		Command command;
		std::string no, name;
		for (size_t n = more - 1; n >= 1; n--) {
			std::vector<std::string> head(words.begin() + 1, words.begin() + 1 + ptrdiff_t(n));
			const std::string wrong = rvui::SetTyped(w, Joined(head, 0), Joined(words, 1 + n), command);
			if (wrong.empty()) { name = Joined(head, 0); no.clear(); break; }
			if (no.empty() || !wrong.starts_with("There is no setting")) no = wrong;
		}
		if (name.empty()) { this->Wrong(no); return true; }
		const Result r = this->host->Do(command);
		if (!r.ok) { this->Wrong(r.message.empty() ? "This is not possible." : r.message); return true; }
		this->console.Run(this->host->Now(), rvui::Ask(), "settings \"" + name + "\"");
	} else if (word == "close") {
		if (!more) return usage();
		const uint8_t id = this->CompanyOf(rest);
		if (!id) return true;
		const std::string name = ItemOf(e.companies, id).name;
		this->Look({What::CloseCompany, id, 0, "", {}}, name + " is closed.");
	} else if (word == "rival") {
		const Result r = this->host->Do({0, EconomyCommand{StartCompany{true}}});
		if (!r.ok) this->Wrong(r.message.empty() ? "This is not possible." : r.message);
		else this->Say("A company of the computer begins.");
	} else if (word == "history") {
		const auto &all = this->host->History();
		for (size_t i = all.size() > 20 ? all.size() - 20 : 0; i < all.size(); i++) {
			const on::Deed &d = all[i];
			const auto company = e.companies.find(d.company);
			this->Say((d.name.empty() ? "The server" : d.name) + (company == e.companies.end() ? "" : " (" + company->second.name + ")") + " " + d.what + (d.x || d.y ? ", at " + std::to_string(d.x / 1000) + " " + std::to_string(d.y / 1000) : "") + (d.cost ? ", for " + rvui::Cash(d.cost) : ""));
		}
		if (all.empty()) this->Say("Nobody has done anything since the server started.");
	} else if (word == "save") {
		if (!this->MayWrite(more ? rvui::GameLoop::FileFor(rest) : "")) return true;
		if (more) {
			this->save_file = rvui::GameLoop::FileFor(rest); this->save_name = rest;
			if (this->save_file.empty() || rest.size() > 100 || this->save_file.starts_with(AUTOSAVE)) { this->save_file.clear(); this->save_name.clear(); this->Wrong("This name is not possible for a saved game."); return true; }
		}
		this->Look({What::Save, 0, 0, "", {}}, "The world is being saved.");
	} else if (word == "saves") {
		const std::vector<Saved> all = this->Saves();
		for (const Saved &s : all) this->Say(s.problem.empty() ? "\"" + s.card.name + "\", " + rvui::Date(s.card.day) + (s.card.company.empty() ? "" : ", " + s.card.company) + ", " + std::to_string(s.card.width) + " km" : s.file + ": " + s.problem);
		if (all.empty()) this->Say("There are no saved games.");
	} else if (word == "open") {
		if (!more) return usage();
		std::string file;
		for (const Saved &s : this->Saves()) if (file.empty() && (rvui::Lower(s.card.name) == low || rvui::Lower(s.file) == low)) file = s.problem.empty() ? s.file : "";
		if (file.empty()) { this->Wrong("There is no saved game \"" + rest + "\" that can be opened. Type saves to see them."); return true; }
		if (!this->MayWrite("open")) return true;
		/* What the save of now may not write over. */
		if (file.starts_with(AUTOSAVE)) this->slot = int(NumberIn(Cut(file, std::string(AUTOSAVE).size())));
		this->next = Next{false, file};
		this->Say("The server opens it now. The players can come back in a moment.");
	} else if (word == "new") {
		if (more > 1 || (more && (!IsNumber(rest) || !NumberIn(rest)))) return usage();
		if (!this->MayWrite("new")) return true;
		std::ifstream in(this->folder / "server.txt", std::ios::binary);
		if (in) {
			Plan fresh;
			if (const std::string no = ReadPlan(std::string((std::istreambuf_iterator<char>(in)), {}), fresh); !no.empty()) { this->Wrong("server.txt: " + no); return true; }
			this->plan.shelf = fresh.shelf; this->plan.addons = fresh.addons; this->plan.world = fresh.world;
		}
		if (more) this->plan.world = uint32_t(NumberIn(rest));
		/* With the same add-ons the players can stay. */
		if (this->plan.addons.empty() && rv::Goods().used.empty()) this->Look({What::BeginAgain, 0, 0, "", {}}, "");
		else { this->next = Next{true, ""}; this->Say("The server makes it now. The players can come back in a moment."); }
	} else if (word == "password") {
		if (!here) { this->Wrong("Passwords can only be changed at the server itself."); return true; }
		const std::string which = more ? rvui::Lower(words[1]) : "";
		if ((which != "game" && which != "managers" && which != "control") || more > 2 || (more == 2 && rvui::Lower(words[2]) != "none")) return usage();
		if (more == 2) {
			Keys now = this->keys;
			SetKey(now, which, "");
			if (const std::string no = WriteKeys(this->folder, now); !no.empty()) { this->Wrong(no); return true; }
			this->keys = now;
			this->host->Locks(now.game, now.managers);
			if (which == "control") this->desk.End();
			this->Say(which == "game" ? "Everybody can come in without a password." : which == "managers" ? "Nobody can look after the game from within." : "Nobody can control the server from outside.");
			return true;
		}
		this->asking = which;
		this->Say("Type the password now. It is not shown. Nothing: it stays as it is.");
	} else if (word == "control") {
		if (more) return usage();
		if (!this->desk.Open()) this->Say(!this->plan.control ? "Control from outside is off. To change that: \"Control = yes\" in server.txt." : "Control from outside is closed: it has no password yet, or its port is taken. Type: password control");
		else this->Say("Control from outside is open on port " + std::to_string(this->desk.Port()) + (this->plan.control_everywhere ? ", from every computer. " : ", only from this computer. ") + Many(int64_t(this->desk.Inside()), "program is", "programs are") + " in.");
	} else if (word == "log") {
		if (low != "on" && low != "off") return usage();
		this->plan.log = low == "on";
		this->Say(this->plan.log ? "From now on everything also goes to log.txt, with the chat of the players." : "Nothing goes to log.txt any more.");
	} else if (word == "stop") {
		if (more) return usage();
		this->Say("The server stops.");
		this->stopping = true;
	}
	return true;
}

} // namespace rvserver
