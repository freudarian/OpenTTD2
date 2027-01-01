// Riverfold: what can be found on the web. See rvui/finds.h and Docs/finds.md.
#include "rvui/finds.h"
#include "rv/paths.h"
#include "rv/save.h"
#include "rv/script.h"
#include "rvui/heights.h"
#include "rvui/kept.h"
#include "rvui/own_music.h"
#include "rvui/style.h"
#include <algorithm>
#include <fstream>
#include <set>

namespace rvui {

using namespace rv;
namespace fs = std::filesystem;

static constexpr size_t KINDS = size_t(FindKind::COUNT), MOST_FINDS = 5000, AT_ONCE = 4;
/** How each kind is written, and how large it may be. A list of one path is always the key with this ending. */
struct KindSpec { const char *word, *icon, *name, *many, *ending; uint64_t most_file, most; size_t most_files; Window opens; const char *where; };
static constexpr KindSpec SPECS[KINDS] = {
	{"addon", "Addons", "Add-on", "Add-ons", "", MOST_FILE, MOST_OF_FILES, MOST_FILES + 1, Window::AddOns, "Choose it under \"Add-ons\" in a new game."},
	{"scenario", "Goals", "Scenario", "Scenarios", ".riverfold", 128u << 20, 128u << 20, 1, Window::None, "It stands with your saved games."},
	{"land", "Heights", "Land", "Land", ".png", 64u << 20, 64u << 20, 1, Window::NewGame, "Choose it under \"From a picture\" in a new game."},
	{"music", "Music", "Music", "Music", ".mp3", 32u << 20, 256u << 20, 40, Window::Music, "It plays with your own songs."},
	{"script", "Story", "Story or rival", "Stories", ".txt", 1u << 20, 1u << 20, 1, Window::None, "Load it in a game, under \"Written by players\"."},
};
static const KindSpec &Of(FindKind kind) { return SPECS[std::min(size_t(kind), KINDS - 1)]; }
const char *WordOf(FindKind kind) { return Of(kind).word; }

static uint64_t IdOf(FindKind kind, const std::string &key)
{
	uint64_t h = 1469598103934665603ull ^ uint64_t(kind);
	for (const char c : key) h = (h ^ uint8_t(c)) * 1099511628211ull;
	return h | 1; // Never 0.
}
uint64_t Find::Id() const { return IdOf(this->kind, this->key); }

static std::string Megabytes(uint64_t bytes)
{
	if (bytes < 1048576) return std::to_string(std::max<uint64_t>(1, (bytes + 512) / 1024)) + " kB";
	const uint64_t tenths = (bytes * 10 + 524288) / 1048576;
	return Count(int64_t(tenths / 10)) + (tenths < 1000 ? "." + std::to_string(tenths % 10) : "") + " MB";
}

/* ---------------------------------------------------------------- The list */

static bool GoodKey(const std::string &s) { return !s.empty() && s.size() <= 40 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos && CanBeWritten(s); }
static bool GoodName(const std::string &s, size_t most) { return !s.empty() && s.size() <= most && s.find_first_not_of(' ') != std::string::npos && IsText(s); }
static bool GoodPage(const std::string &s) { return s.size() > 12 && s.size() <= 300 && s.compare(0, 8, "https://") == 0 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~/?#=&%:+,") == std::string::npos; }
static bool PrintFrom(const std::string &hex, secret::Key &out)
{
	if (hex.size() != out.size() * 2) return false;
	for (size_t i = 0; i < hex.size(); i++) {
		const char c = hex[i];
		const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
		if (v < 0) return false;
		out[i / 2] = uint8_t(i % 2 ? out[i / 2] << 4 | v : v);
	}
	return true;
}
static std::string Word(std::string &rest)
{
	const size_t end = std::min(rest.find(' '), rest.size()), next = std::min(rest.find_first_not_of(' ', end), rest.size());
	std::string word = Cut(rest, 0, end);
	rest = Cut(rest, next);
	return word;
}
/** "1234 <64 letters> models/house.glb" */
static bool FileFrom(std::string rest, Find::File &out)
{
	const int64_t size = NumberIn(Word(rest), -1);
	if (size <= 0 || !PrintFrom(Word(rest), out.print)) return false;
	out.size = uint64_t(size); out.path = rest;
	return rest == "addon.txt" || CanBeWritten(rest);
}
static std::string Wrong(const Find &f)
{
	const KindSpec &k = Of(f.kind);
	if (!GoodKey(f.key)) return "its key is not possible.";
	if (!GoodName(f.name, 60) || (!f.maker.empty() && !GoodName(f.maker, 60)) || (!f.license.empty() && !GoodName(f.license, 60)) || (!f.about.empty() && !GoodName(f.about, 600))) return "a text is missing, or too long.";
	if (f.version < 1) return "its version is not possible.";
	if (f.files.empty() || f.files.size() > k.most_files || f.Size() > k.most) return "it has no files, too many, or too large ones.";
	std::set<std::string> paths;
	for (const Find::File &file : f.files) {
		if (file.size > k.most_file) return "a file is too large.";
		if (!paths.insert(Lower(file.path)).second) return "a file stands there twice.";
		if (*k.ending && (file.path.find('/') != std::string::npos || file.path.size() <= std::string_view(k.ending).size() || !file.path.ends_with(k.ending))) return "a file is of another kind.";
		if (k.most_files == 1 && file.path != f.key + k.ending) return "its file must be called " + f.key + k.ending + ".";
	}
	if (f.kind == FindKind::AddOn && !paths.contains("addon.txt")) return "its addon.txt is missing.";
	if (f.picture && f.picture->size > MOST_PICTURE_BYTES) return "its picture is too large.";
	return "";
}

bool ReadFinds(const std::string &text, FindList &out, std::vector<std::string> &problems)
{
	out = {};
	if (text.size() > MOST_LIST) return false;
	bool begun = false, open = false;
	Find now;
	std::string bad;                       // Why the one that is being read is left out.
	std::set<std::pair<uint64_t, int32_t>> known;
	auto close = [&] {
		if (!open) return;
		open = false;
		if (bad.empty()) bad = Wrong(now);
		if (bad.empty() && !known.insert({now.Id(), now.version}).second) bad = "it stands there twice.";
		if (bad.empty() && out.all.size() >= MOST_FINDS) bad = "the list is too long.";
		if (bad.empty()) out.all.push_back(std::move(now)); else if (problems.size() < 100) problems.push_back(ShortText(now.key, 40) + ": " + bad);
	};
	for (size_t at = 0; at < text.size();) {
		const size_t end = std::min(text.find('\n', at), text.size());
		std::string rest = Cut(text, at, end - at);
		at = end + 1;
		if (!rest.empty() && rest.back() == '\r') rest.pop_back();
		if (rest.empty() || rest[0] == '#') continue;
		const bool inside = rest[0] == '\t';
		if (inside) rest.erase(0, 1);
		if (!IsText(rest)) { if (!begun) return false; bad = "a line is no text."; continue; }
		const std::string word = Word(rest);
		if (!begun) { if (word != "finds" || rest != "1") return false; begun = true; continue; }
		if (!inside) {
			close();
			if (word == "rules" && GoodPage(rest)) out.rules = rest;
			else if (word == "report" && GoodPage(rest)) out.report = rest;
			else if (word == "find") {
				open = true; bad.clear(); now = {};
				const std::string kind = Word(rest);
				size_t k = 0;
				while (k < KINDS && kind != SPECS[k].word) k++;
				if (k == KINDS) bad = "this game doesn't know such a thing."; else now.kind = FindKind(k);
				now.key = Word(rest);
				now.version = int32_t(std::clamp<int64_t>(NumberIn(rest), 0, 1000000000));
			}
			continue;                      // What a later game understands is passed over.
		}
		if (!open || !bad.empty()) continue;
		if (word == "name") now.name = rest;
		else if (word == "maker") now.maker = rest;
		else if (word == "license") now.license = rest;
		else if (word == "about") now.about = rest;
		else if (word == "day") now.day = int32_t(std::clamp<int64_t>(NumberIn(rest), 0, 99991231));
		else if (word == "game") now.game = int32_t(std::clamp<int64_t>(NumberIn(rest), 0, 1000000));
		else if (word == "by-player") now.player = true;
		else if (word == "needs") { AddOn::Need n; n.key = Word(rest); n.version = int32_t(std::clamp<int64_t>(NumberIn(rest, 1), 1, 1000000000)); if (!GoodKey(n.key) || now.needs.size() >= 20) bad = "what it needs is not clear."; else now.needs.push_back(std::move(n)); }
		else if (word == "file" || word == "picture") {
			Find::File f;
			if (!FileFrom(rest, f) || now.files.size() > MOST_FILES) { bad = "a file is not clear."; continue; }
			if (word == "picture") now.picture = std::move(f); else now.files.push_back(std::move(f));
		}
	}
	close();
	return begun;
}

std::string TextOf(const FindList &list)
{
	std::string out = "finds 1\n";
	auto line = [&](const char *word, const std::string &what) { if (!what.empty()) out += std::string(word) + " " + what + "\n"; };
	auto file = [](const Find::File &f) { return std::to_string(f.size) + " " + secret::TextOf(f.print) + " " + f.path; };
	line("rules", list.rules); line("report", list.report);
	for (const Find &f : list.all) {
		out += std::string("find ") + WordOf(f.kind) + " " + f.key + " " + std::to_string(f.version) + "\n";
		line("\tname", f.name); line("\tmaker", f.maker); line("\tlicense", f.license); line("\tabout", f.about);
		if (f.day) line("\tday", std::to_string(f.day));
		if (f.game) line("\tgame", std::to_string(f.game));
		if (f.player) out += "\tby-player\n";
		for (const AddOn::Need &n : f.needs) line("\tneeds", n.key + " " + std::to_string(n.version));
		for (const Find::File &one : f.files) line("\tfile", file(one));
		if (f.picture) line("\tpicture", file(*f.picture));
	}
	return out;
}

/* ---------------------------------------------------------------- Is it what it says? */

static bool Same(const Find::File &file, const std::vector<uint8_t> &bytes) { return bytes.size() == file.size && secret::Same(secret::Sha256(bytes.data(), bytes.size()), file.print); }

std::string WhyNotFind(const Find &find, const std::vector<std::vector<uint8_t>> &bytes)
{
	if (const std::string no = Wrong(find); !no.empty()) return "It can't be used: " + no;
	if (bytes.size() != find.files.size()) return "It is not complete.";
	for (size_t i = 0; i < bytes.size(); i++) if (!Same(find.files[i], bytes[i])) return "It arrived damaged.";
	const std::string first(bytes[0].begin(), bytes[0].end());
	std::string no;
	switch (find.kind) {
		case FindKind::AddOn: {
			std::vector<std::string> paths;
			AddOn a;
			for (size_t i = 0; i < bytes.size(); i++) {
				const std::string &path = find.files[i].path;
				if (path != "addon.txt") { if (no = WhyNotFile(path, bytes[i]); !no.empty()) return path + ": " + no; paths.push_back(path); continue; }
				std::vector<AddOnProblem> problems;
				if (!ReadAddOn(std::string(bytes[i].begin(), bytes[i].end()), a, problems)) return "This game can't read it" + (problems.empty() ? "." : ": " + problems[0].text);
			}
			std::sort(paths.begin(), paths.end());
			if (a.key != find.key || a.version != find.version) return "It is another add-on than the list says.";
			if (paths != FilesOf(a)) return "Its files are not those that its text names.";
			return "";
		}
		case FindKind::Scenario: {
			SaveCard card;
			if (!ReadCard(bytes[0], card, no)) return no;
			return WholeSave(bytes[0]) ? "" : "It is damaged.";
		}
		case FindKind::Land: { HeightPicture picture; return ReadHeights(first, picture); }
		case FindKind::Music:
			/* The whole song is opened once it stands on the disk: see Store. */
			for (const auto &b : bytes) if (!(b.size() > 128 && ((b[0] == 'I' && b[1] == 'D' && b[2] == '3') || (b[0] == 0xFF && (b[1] & 0xE0) == 0xE0)))) return "It is no MP3.";
			return "";
		case FindKind::Script: {
			if (no = WhyNotFile(find.files[0].path, bytes[0]); !no.empty()) return no;
			std::vector<ScriptProblem> problems;
			return ReadScript(LinesOf(first), problems) ? "" : "This game can't read it" + (problems.empty() ? std::string(".") : ": " + problems[0].text);
		}
		default: return "This game doesn't know such a thing.";
	}
}

/* ---------------------------------------------------------------- The disk */

void FetchFile(const std::string &path, Download &into)
{
	std::error_code no;
	const fs::path file = PathOfText(path);
	std::ifstream in(file, std::ios::binary);
	const uint64_t size = uint64_t(fs::file_size(file, no));
	if (no || !in) into.problem = "It is not there.";
	else if (size > into.most) into.problem = "It is larger than the list says.";
	else {
		into.bytes.resize(size_t(size));
		if (size && !in.read(reinterpret_cast<char *>(into.bytes.data()), std::streamsize(size))) into.problem = "It cannot be read.";
		into.have = size;
	}
	into.over = true;
}

static secret::Key PrintOf(const std::string &text) { return secret::Sha256(reinterpret_cast<const uint8_t *>(text.data()), text.size()); }
static const Find::File *TextFile(const Find &f) { for (const Find::File &one : f.files) if (one.path == "addon.txt") return &one; return nullptr; }

/** The folder of something, and the name of a file in it. An add-on has a folder for each version, so that two never mix. Empty: nowhere. */
static fs::path FolderOf(const FindPlaces &places, const Find &f)
{
	switch (f.kind) {
		case FindKind::AddOn: {
			const Find::File *text = TextFile(f);
			return text ? places.addons / PathOfText(f.key + "-" + Cut(secret::TextOf(text->print), 0, 8)) : fs::path();
		}
		case FindKind::Scenario: return places.scenarios;
		case FindKind::Music: return places.music / PathOfText(f.key);
		default: return places.files;
	}
}
/** A scenario stands among the saved games, and its name must never be that of one which the game writes itself. */
static std::string NameIn(const Find &f, const std::string &path) { return f.kind == FindKind::Scenario ? "Scenario " + path : path; }
static bool IsThere(const fs::path &file) { std::error_code no; return fs::symlink_status(file, no).type() != fs::file_type::not_found; }
/** It is exactly as it came. */
static bool Untouched(const fs::path &folder, const std::string &name, const Find::File &file) { std::vector<uint8_t> b; return ReadBelow(folder, name, file.size, b) && Same(file, b); }

static FindList Record(const fs::path &file)
{
	Download d;
	d.most = MOST_LIST;
	std::string text;
	if (TextOfPath(file, text)) FetchFile(text, d);
	FindList out;
	std::vector<std::string> problems;
	ReadFinds(std::string(d.bytes.begin(), d.bytes.end()), out, problems);
	return out;
}

/** Takes away what came from the list, and nothing that the player changed or added. False: something had to stay. */
static bool Away(const FindPlaces &places, const Find &f, const std::set<std::string> &keep = {})
{
	const fs::path folder = FolderOf(places, f);
	bool all = true;
	std::error_code no;
	for (const Find::File &file : f.files) {
		const std::string name = NameIn(f, file.path);
		if (keep.contains(name)) continue;
		const fs::path path = folder / PathOfText(name);
		if (!IsThere(path)) continue;
		if (!Untouched(folder, name, file) || !fs::remove(path, no)) { all = false; continue; }
		/* Folders that are empty now. fs::remove leaves one that is not. */
		if (f.kind == FindKind::AddOn || f.kind == FindKind::Music) for (fs::path up = path.parent_path(); up != folder.parent_path() && up.native().size() >= folder.native().size() && fs::remove(up, no); up = up.parent_path()) {}
	}
	return all;
}

std::string Finds::Store(const FindPlaces &places, const Find &find, const std::vector<std::vector<uint8_t>> &bytes)
{
	if (std::string no = WhyNotFind(find, bytes); !no.empty()) return no;
	const fs::path folder = FolderOf(places, find);
	if (folder.empty() || places.record.empty()) return "There is no folder for it.";
	std::error_code error;
	fs::path disk = folder;
	while (!IsThere(disk) && disk.has_relative_path()) disk = disk.parent_path();
	if (const fs::space_info room = fs::space(disk, error); !error && room.available < find.Size() + (64u << 20)) return "The disk is full.";
	/* The player has this add-on in a folder of another name: only what is missing there comes in. */
	if (const Find::File *text = find.kind == FindKind::AddOn ? TextFile(find) : nullptr) for (const HeldAddOn &held : AddOnsIn(places.addons)) if (held.folder != folder && secret::Same(PrintOf(held.text), text->print)) {
		std::string no;
		for (size_t i = 0; i < bytes.size() && no.empty(); i++) if (!IsThere(held.folder / PathOfText(find.files[i].path))) no = WriteBelow(held.folder, find.files[i].path, bytes[i]);
		return no;
	}
	FindList record = Record(places.record);
	/* A file of the player with this name stays. */
	std::set<std::string> names, before;
	for (const Find::File &file : find.files) {
		const std::string name = NameIn(find, file.path);
		names.insert(name);
		if (IsThere(folder / PathOfText(name))) before.insert(name);
		if (!IsThere(folder / PathOfText(name)) || Untouched(folder, name, file)) continue;
		bool ours = find.kind == FindKind::AddOn && !IsThere(folder / "addon.txt"); // It was being written when the program ended.
		for (const Find &old : record.all) if (old.Id() == find.Id()) for (const Find::File &was : old.files) ours |= NameIn(old, was.path) == name && Untouched(folder, name, was);
		if (!ours) return "There is a file of your own with this name already: " + name + ". Move it away first.";
	}
	std::string no;
	/* The text of an add-on comes last: without it nobody takes the folder for an add-on. */
	for (const bool text : {false, true}) for (size_t i = 0; i < bytes.size() && no.empty(); i++) if ((find.files[i].path == "addon.txt") == text) { no = WriteBelow(folder, NameIn(find, find.files[i].path), bytes[i]); }
	if (no.empty() && find.kind == FindKind::Music) for (const Find::File &file : find.files) if (!SongFile::Open(folder / PathOfText(file.path))) no = "This song can't be played: " + file.path;
	const auto here = [&](const Find &old) { return old.Id() == find.Id() && old.version == find.version; };
	if (no.empty()) {
		std::erase_if(record.all, here);
		record.all.push_back(find);
		/* The older ones are written out of the record first: a file too many is better than one that nobody knows. */
		std::vector<Find> older;
		for (const Find &old : record.all) if (old.Id() == find.Id() && old.version < find.version) older.push_back(old);
		std::erase_if(record.all, [&](const Find &old) { return old.Id() == find.Id() && old.version < find.version; });
		if (!WriteBeside(places.record, TextOf(record))) no = "It cannot be written. Perhaps the disk is full.";
		else for (const Find &old : older) Away(places, old, find.kind == FindKind::AddOn ? std::set<std::string>() : names);
	}
	if (!no.empty()) Away(places, find, before);
	return no;
}

std::string Finds::Remove(const FindPlaces &places, const Find &find)
{
	FindList record = Record(places.record);
	bool any = false, all = true;
	for (const Find &f : record.all) if (f.Id() == find.Id()) { any = true; all &= Away(places, f); }
	if (!any) return "It did not come from here, so the game leaves it alone.";
	std::erase_if(record.all, [&](const Find &f) { return f.Id() == find.Id(); });
	if (!WriteBeside(places.record, TextOf(record))) return "It cannot be written. Perhaps the disk is full.";
	return all ? "" : "A file that you changed stays where it is.";
}

Finds::Ground Finds::See(const FindPlaces &places, const std::vector<UsedAddOn> &used)
{
	Ground out;
	for (Find &f : Record(places.record).all) {
		const fs::path folder = FolderOf(places, f);
		const auto there = std::count_if(f.files.begin(), f.files.end(), [&](const Find::File &file) { return IsThere(folder / PathOfText(NameIn(f, file.path))); });
		if (!there) continue;
		if (size_t(there) < f.files.size()) out.torn.insert(f.Id());
		out.got.push_back(std::move(f));
	}
	for (const fs::path &shelf : places.shelves) for (const HeldAddOn &held : AddOnsIn(shelf)) {
		AddOn a;
		std::vector<AddOnProblem> problems;
		if (ReadAddOn(held.text, a, problems)) { int32_t &v = out.addons[a.key]; v = std::max(v, a.version); }
	}
	for (const UsedAddOn &u : used) {
		/* On one shelf is enough. */
		std::vector<LackingAddOn> lacks;
		bool whole = places.shelves.empty();
		for (const fs::path &shelf : places.shelves) if (std::vector<LackingAddOn> now = Lacking(shelf, {u}); now.empty()) whole = true; else lacks = std::move(now);
		if (!whole && !lacks.empty()) out.lacks.push_back({lacks[0].name, lacks[0].version, PrintOf(u.text)});
	}
	return out;
}

/* ---------------------------------------------------------------- What happens */

Finds::Finds(std::string address, FindPlaces places, Fetch fetch, int32_t game) : address(std::move(address)), places(std::move(places)), fetch(std::move(fetch)), game(game)
{
	while (!this->address.empty() && this->address.back() == '/') this->address.pop_back();
}
Finds::~Finds()
{
	for (const auto &d : {this->listing, this->seeing}) if (d) d->stop = true;
	for (Order &o : this->orders) for (const auto &d : o.files) d->stop = true;
	if (this->work) this->work->thread.join();
}

/** In an address every other sign is written as %20. */
static std::string Escaped(const std::string &path)
{
	std::string out;
	for (const char c : path) if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~' || c == '/') out += c; else { out += '%'; for (const int half : {uint8_t(c) >> 4, uint8_t(c) & 15}) out += "0123456789ABCDEF"[half]; }
	return out;
}
void Finds::Call(const std::string &path, std::shared_ptr<Download> into) { this->fetch(this->address + "/" + (this->address.starts_with("https://") ? Escaped(path) : path), std::move(into)); }

void Finds::Look()
{
	if (this->listing || this->address.empty()) return;
	this->problem.clear();
	this->listing = std::make_shared<Download>();
	this->listing->most = MOST_LIST;
	this->turn++;
	this->Call("finds.txt", this->listing);
}
void Finds::Used(std::vector<UsedAddOn> now)
{
	const bool same = now.size() == this->used.size() && std::equal(now.begin(), now.end(), this->used.begin(), [](const UsedAddOn &a, const UsedAddOn &b) { return a.text == b.text; });
	if (!same) { this->used = std::move(now); this->stale = true; }
}

void Finds::Begin(std::unique_ptr<Work> next, SafeFunction<void(Work &)> what)
{
	this->work = std::move(next);
	this->stale = false;
	this->work->thread = std::thread([w = this->work.get(), what = std::move(what), places = this->places, used = this->used] { what(*w); w->ground = See(places, used); w->over = true; }); // throws: no, only when the computer has no room for one more thread, as with memory.
}

void Finds::End()
{
	const std::unique_ptr<Work> w = std::move(this->work);
	w->thread.join();
	this->ground = std::move(w->ground);
	this->turn++;
	if (w->listed) {
		if (w->problem.empty()) { this->list = std::move(w->list); this->known = true; this->pictures.clear(); } else this->problem = w->problem;
	} else if (!w->find.key.empty()) {
		this->changed[size_t(w->find.kind)] = true;
		if (!w->problem.empty()) this->Tell(w->find.name + ": " + w->problem, false);
		else if (w->dropped) this->Tell(w->find.name + " is taken away.", true);
		else this->Tell(w->find.name + " is here. " + Of(w->find.kind).where, true);
	}
}

void Finds::Update()
{
	if (this->work && this->work->over) this->End();
	if (this->seeing && this->seeing->over) {
		const auto d = std::move(this->seeing);
		this->seeing = nullptr;
		std::vector<uint8_t> &to = this->pictures[this->seen]; // Empty when it is not what the list says.
		for (const Find &f : this->list.all) if (f.picture && f.Id() == this->seen && d->problem.empty() && Same(*f.picture, d->bytes) && WhyNotFile("picture.png", d->bytes).empty()) to = std::move(d->bytes);
		this->turn++;
	}
	if (this->wanted && !this->seeing && !this->pictures.contains(this->wanted)) {
		const Find *of = nullptr;
		for (const Find &f : this->list.all) if (f.Id() == this->wanted && f.picture && (!of || f.version > of->version)) of = &f;
		if (this->pictures.size() > 20) this->pictures.clear();
		if (!of) this->pictures[this->wanted];
		else { this->seen = this->wanted; this->seeing = std::make_shared<Download>(); this->seeing->most = of->picture->size; this->Call(of->Folder() + of->picture->path, this->seeing); }
	}
	/* The first order: a few files at the same time. */
	if (!this->orders.empty()) {
		Order &o = this->orders.front();
		size_t under_way = 0;
		for (const auto &d : o.files) if (!d->over) under_way++; else if (!d->problem.empty()) {
			const std::string why = o.find.name + ": " + d->problem;
			for (const auto &each : o.files) each->stop = true;
			this->orders.pop_front();
			this->Tell(why, false);
			return;
		}
		while (o.files.size() < o.find.files.size() && under_way < AT_ONCE) {
			const Find::File &f = o.find.files[o.files.size()];
			auto d = std::make_shared<Download>();
			d->most = f.size;
			o.files.push_back(d);
			under_way++;
			this->Call(o.find.Folder() + f.path, d);
		}
		uint64_t have = 0;
		for (const auto &d : o.files) have += d->have;
		if (have / (o.find.Size() / 50 + 1) != this->shown) { this->shown = have / (o.find.Size() / 50 + 1); this->turn++; }
	}
	if (this->work) return;
	if (this->listing && this->listing->over) {
		auto next = std::make_unique<Work>();
		next->listed = true;
		this->Begin(std::move(next), [d = std::move(this->listing)](Work &w) {
			std::vector<std::string> problems;
			if (!d->problem.empty()) w.problem = d->problem;
			else if (!ReadFinds(std::string(d->bytes.begin(), d->bytes.end()), w.list, problems)) w.problem = "What came is no list of Riverfold.";
		});
		this->listing = nullptr;
	} else if (!this->drops.empty()) {
		auto next = std::make_unique<Work>();
		next->find = std::move(this->drops.front()); next->dropped = true;
		this->drops.pop_front();
		this->Begin(std::move(next), [places = this->places](Work &w) { w.problem = Remove(places, w.find); });
	} else if (!this->orders.empty() && this->orders.front().files.size() == this->orders.front().find.files.size() && std::all_of(this->orders.front().files.begin(), this->orders.front().files.end(), [](const auto &d) { return d->over.load(); })) {
		auto next = std::make_unique<Work>();
		next->find = this->orders.front().find;
		this->Begin(std::move(next), [places = this->places, files = std::move(this->orders.front().files)](Work &w) {
			std::vector<std::vector<uint8_t>> bytes;
			for (const auto &d : files) bytes.push_back(std::move(d->bytes));
			w.problem = Store(places, w.find, bytes);
		});
		this->orders.pop_front();
	} else if (this->stale) this->Begin(std::make_unique<Work>(), [](Work &) {});
}

const Find *Finds::Newest(FindKind kind, const std::string &key) const
{
	const Find *out = nullptr, *later = nullptr;
	for (const Find &f : this->list.all) if (f.kind == kind && f.key == key) { const Find *&to = f.game <= this->game ? out : later; if (!to || f.version > to->version) to = &f; }
	return out ? out : later;              // Only one for a later game: the window says so.
}
int32_t Finds::Here(const Find &find) const
{
	int32_t v = 0;
	if (this->ground.torn.contains(find.Id())) return 0;
	for (const Find &f : this->ground.got) if (f.Id() == find.Id()) v = std::max(v, f.version);
	if (find.kind == FindKind::AddOn) if (const auto i = this->ground.addons.find(find.key); i != this->ground.addons.end()) v = std::max(v, i->second);
	return v;
}
bool Finds::Ours(const Find &find) const { return std::any_of(this->ground.got.begin(), this->ground.got.end(), [&](const Find &f) { return f.Id() == find.Id(); }); }
const Finds::Order *Finds::Coming(uint64_t id) const { for (const Order &o : this->orders) if (o.find.Id() == id) return &o; return nullptr; }
const Find *Finds::Exactly(const Lack &lack) const
{
	for (const Find &f : this->list.all) if (const Find::File *text = f.kind == FindKind::AddOn ? TextFile(f) : nullptr; text && secret::Same(text->print, lack.print)) return &f;
	return nullptr;
}

std::string Finds::Get(const Find &find)
{
	if (find.game > this->game) return "This needs a newer Riverfold.";
	/* What it needs comes first. A list could go round in a circle, so each one only once. */
	std::vector<Find> all = {find};
	for (size_t i = 0; i < all.size(); i++) for (const AddOn::Need &n : std::vector<AddOn::Need>(all[i].needs)) {
		if (const auto here = this->ground.addons.find(n.key); here != this->ground.addons.end() && here->second >= n.version) continue;
		if (std::any_of(all.begin(), all.end(), [&](const Find &f) { return f.kind == FindKind::AddOn && f.key == n.key; })) continue;
		const Find *more = this->Newest(FindKind::AddOn, n.key);
		if (!more || more->version < n.version || more->game > this->game) return "It needs the add-on " + n.key + ", and that is not in the list.";
		all.push_back(*more);
	}
	for (auto f = all.rbegin(); f != all.rend(); ++f) if (!this->Coming(f->Id()) && !(this->work && this->work->find.Id() == f->Id() && !this->work->dropped)) this->orders.push_back({std::move(*f), {}});
	this->turn++;
	return "";
}
std::string Finds::Drop(const Find &find)
{
	if (!this->Ours(find)) return "It did not come from here, so the game leaves it alone.";
	this->drops.push_back(find);
	this->turn++;
	return "";
}
void Finds::Stop(uint64_t id)
{
	for (auto o = this->orders.begin(); o != this->orders.end(); ++o) if (o->find.Id() == id) { for (const auto &d : o->files) d->stop = true; this->orders.erase(o); this->turn++; return; }
}

bool Finds::Take(Message &out) { if (this->messages.empty()) return false; out = std::move(this->messages.front()); this->messages.pop_front(); return true; }
bool Finds::Changed(FindKind kind) { return std::exchange(this->changed[size_t(kind)], false); }
const std::vector<uint8_t> *Finds::PictureOf(uint64_t key) const { const auto i = this->pictures.find(key); return i == this->pictures.end() || i->second.empty() ? nullptr : &i->second; }

/* ---------------------------------------------------------------- The window */

static std::string DayText(int32_t day) { char t[16]; std::snprintf(t, sizeof t, "%04d-%02d-%02d", day / 10000, day / 100 % 100, day % 100); return t; }
static Act Runs(SafeFunction<std::string()> what) { Act a; a.run = std::move(what); return a; }

Button FindMore(const Ask &ask, int32_t id, FindKind kind)
{
	Ask there;
	there.window = Window::Finds; there.company = ask.company; there.player = ask.player; there.taste = ask.taste; there.tab = 1 + int32_t(kind);
	return Press(id, "Search", "Find more", "Look on the web for " + Lower(Of(kind).many), Go(there));
}

Sheet Finds::Make(const Ask &ask)
{
	Sheet s;
	s.title = "Find more"; s.icon = "Addons"; s.company = ask.company;
	const int32_t tab = std::clamp(ask.tab, 0, int32_t(KINDS));
	const auto Ready = [&] { if (ask.taste) Dress(ask.taste->style, s); s.stamp = DigestOf(s); return std::move(s); };
	this->wanted = ask.picked.empty() ? 0 : ask.picked[0];

	/* One row for each thing, whatever its version. What is here and no longer in the list stays in sight, so that it can be taken away. */
	struct Shown { const Find *find; int32_t here; bool ours, newer; };
	std::map<uint64_t, Shown> all;
	for (const std::vector<Find> *from : {&this->list.all, &this->ground.got}) for (const Find &f : *from) if (!all.contains(f.Id())) {
		const Find *best = this->Newest(f.kind, f.key);
		if (!best) best = &f;
		const int32_t here = this->Here(*best);
		all[f.Id()] = {best, here, this->Ours(*best), here > 0 && best->version > here && best->game <= this->game};
	}
	/* One button for getting, updating and stopping, the same in the list and below it. */
	auto get = [&](const Shown &x, int32_t id, bool large) {
		const Find &f = *x.find;
		if (this->Coming(f.Id())) return Press(id, "Close", large ? "Stop" : "", "Stop this download", Runs([this, n = f.Id()] { this->Stop(n); return std::string(); }));
		const bool saving = this->work && this->work->find.Id() == f.Id();
		Button b = Press(id, x.newer ? "Up" : "Down", large ? (x.newer ? "Update" : "Get") + std::string(", ") + Megabytes(f.Size()) : "", x.newer ? "Get the new version in the place of yours" : "Get this, and what it needs", Runs([this, f] { return this->Get(f); }));
		b.shape = Shape::Main;
		return Grey(b, f.game > this->game ? "This needs a newer Riverfold." : saving ? "It is being written on the disk." : x.here && !x.newer ? "You have it." : "");
	};
	auto drop = [&](const Shown &x, int32_t id, bool large) {
		Input sure;
		sure.need = Need::Sure; sure.question = "Take " + x.find->name + " away?" + (x.find->kind == FindKind::AddOn ? " Saved games that use it still open, without its pictures and sounds." : "");
		Button b = Press(id, "Bin", large ? "Take away" : "", "Take it off this computer", sure, [this, f = *x.find](const Given &) { return Runs([this, f] { return this->Drop(f); }); });
		if (large) b.shape = Shape::Danger;
		return Grey(b, x.ours ? "" : x.here ? "You put it there yourself, so the game leaves it alone." : "You don't have it.");
	};

	/* One thing by itself. */
	if (const auto i = all.find(this->wanted); i != all.end()) {
		const Shown &x = i->second;
		const Find &f = *x.find;
		s.title = f.name; s.icon = Of(f.kind).icon;
		Ask list = ask;
		list.picked.clear();
		s.back = list;
		Part about;
		if (this->PictureOf(this->wanted)) { Row r; Cell c; c.picture = true; c.key = this->wanted; r.cells = {c}; about.rows.push_back(std::move(r)); }
		if (!f.about.empty()) about.rows.push_back(Sentence(f.about));
		s.parts.push_back(std::move(about));
		Part facts;
		facts.kind = Part::Kind::Facts;
		Cell maker = Say(f.maker.empty() ? f.player ? "a player, not Riverfold" : "Riverfold" : f.maker + (f.player ? ", a player and not Riverfold" : ""));
		if (f.player) maker.icon = "Person";
		facts.rows.push_back(Fact("Made by", maker));
		facts.rows.push_back(Fact("Version", Say(std::to_string(f.version) + (f.day ? ", " + DayText(f.day) : "") + (x.newer ? " (you have " + std::to_string(x.here) + ")" : ""))));
		if (!f.license.empty()) facts.rows.push_back(Fact("License", Say(f.license)));
		std::string needs;
		for (const AddOn::Need &n : f.needs) { const Find *other = this->Newest(FindKind::AddOn, n.key); needs += (needs.empty() ? "" : ", ") + (other ? other->name : n.key); }
		if (!needs.empty()) facts.rows.push_back(Fact("Needs", Say(needs)));
		s.parts.push_back(std::move(facts));
		Part does;
		does.kind = Part::Kind::Buttons;
		if (x.here && !x.newer && !this->Coming(this->wanted) && Of(f.kind).opens != Window::None) { Ask there; there.window = Of(f.kind).opens; there.company = ask.company; there.player = ask.player; there.taste = ask.taste; Button b = Press(30, "Next", "Use it", Of(f.kind).where, Go(there)); b.shape = Shape::Main; does.buttons.push_back(std::move(b)); }
		else does.buttons.push_back(get(x, 30, true));
		if (x.ours) does.buttons.push_back(drop(x, 31, true));
		auto web = [&](int32_t id, const char *icon, const char *text, const char *tip, const std::string &to) { if (to.empty()) return; Act a; a.web = to; does.buttons.push_back(Press(id, icon, text, tip, a)); };
		web(32, "Warning", "Report", "Something is wrong with this: tell it on the page of Riverfold", this->list.report);
		web(33, "Rules", "Rules", "What may be in this list", this->list.rules);
		s.parts.push_back(std::move(does));
		return Ready();
	}

	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	for (int32_t i = 0; i <= int32_t(KINDS); i++) {
		Ask then = ask;
		then.tab = i; then.from = 0; then.picked.clear();
		Button b = Press(1 + i, i ? SPECS[i - 1].icon : "List", i ? SPECS[i - 1].many : "All", i ? std::string("Only this: ") + Lower(SPECS[i - 1].many) : "Everything that can be found", Go(then));
		b.shape = Shape::Tab; b.pressed = tab == i;
		tabs.buttons.push_back(std::move(b));
	}
	s.parts.push_back(std::move(tabs));

	std::vector<const Find *> newer;
	for (const auto &[id, x] : all) if (x.newer && !this->Coming(id)) newer.push_back(x.find);

	Part top;
	top.kind = Part::Kind::Buttons;
	top.buttons.push_back(Search(20, ask, "a name or a maker"));
	top.buttons.push_back([&] { Ask then = ask.With(0, ask.Filter(0) ? 0 : 1); Button b = Press(21, "Check", "On this computer", "Only what you have already", Go(then)); b.pressed = ask.Filter(0) != 0; return b; }());
	Button update = Press(22, "Up", newer.empty() ? "Update all" : "Update all: " + std::to_string(newer.size()), "Get the new version of everything that you have", Runs([this] { std::string no; std::vector<Find> due; for (const Find &f : this->list.all) if (const Find *n = this->Newest(f.kind, f.key); n == &f && this->Here(f) && f.version > this->Here(f) && f.game <= this->game) due.push_back(f); for (const Find &f : due) if (std::string why = this->Get(f); no.empty()) no = why; return no; }));
	if (!newer.empty()) update.shape = Shape::Main;
	top.buttons.push_back(Grey(update, newer.empty() ? "You have the newest of everything." : ""));
	Button again = Press(23, "Redo", "", "Look again", Runs([this] { this->Look(); return std::string(); }));
	top.buttons.push_back(Grey(again, this->address.empty() ? "There is no list on the web yet." : this->listing ? "It is looking now." : ""));
	s.parts.push_back(std::move(top));

	if (!this->problem.empty() || this->address.empty() || (!this->known && (this->listing || this->work))) {
		Part why;
		why.rows.push_back(this->address.empty() ? Sentence("There is no list on the web yet.", Tone::Dim) : !this->problem.empty() ? Sentence("The list could not be read. " + this->problem, Tone::Bad) : Sentence("Looking on the web.", Tone::Dim));
		s.parts.push_back(std::move(why));
	}

	/* What the game of now uses, and this computer doesn't have. */
	if (!this->ground.lacks.empty() && this->known) {
		Part lacks;
		lacks.kind = Part::Kind::Facts; lacks.title = "This game lacks";
		std::vector<Find> can;
		uint64_t size = 0;
		bool coming = false;
		for (const Lack &l : this->ground.lacks) {
			const Find *f = this->Exactly(l);
			const bool now = f && this->Coming(f->Id());
			if (f && !now) { can.push_back(*f); size += f->Size(); }
			coming |= now;
			lacks.rows.push_back(Fact(l.name + ", version " + std::to_string(l.version), f ? Say(now ? "On its way" : Megabytes(f->Size()), Tone::Good) : Say("Not in the list", Tone::Warning)));
		}
		Button get = Press(24, "Down", can.empty() ? "Get them" : "Get them, " + Megabytes(size), "Get the pictures and sounds that this game uses", Runs([this, can] { std::string no; for (const Find &f : can) if (std::string why = this->Get(f); no.empty()) no = why; return no; }));
		get.shape = Shape::Main;
		lacks.buttons.push_back(Grey(get, can.empty() ? coming ? "They are on their way." : "They are not in the list." : ""));
		s.parts.push_back(std::move(lacks));
	}

	std::vector<Item> items;
	for (const auto &[id, x] : all) {
		const Find &f = *x.find;
		if ((tab && size_t(f.kind) != size_t(tab - 1)) || (ask.Filter(0) && !x.here && !this->Coming(id))) continue;
		if (!Found(f.name + " " + f.maker + " " + f.key + " " + f.about, ask.find)) continue;
		Item i;
		i.key = id; i.text = Lower(ask.sort == 2 ? f.maker : f.name);
		i.number = ask.sort == 3 ? double(f.Size()) : ask.sort == 0 ? -double(f.day) : 0; // By itself the newest first.
		items.push_back(std::move(i));
	}
	Part table;
	table.kind = Part::Kind::Table;
	table.empty = this->known ? "Nothing with these letters, or of this kind." : "Nothing here yet.";
	table.columns = {Title(ask, 1, "Name", "Alpine valley", false, true), Title(ask, 2, "By", "Somebody", false), Title(ask, 3, "Size", "123.4 MB", true), Title(ask, 0, "", "New version", false)};
	Choose(items, ask, ask.down, table);
	s.from = table.from;
	for (const Item &i : items) {
		const Shown &x = ItemOf(all, i.key);
		const Find &f = *x.find;
		Row r;
		r.key = i.key;
		Cell name = Say(f.name), state;
		name.icon = Of(f.kind).icon; name.tip = f.about;
		if (const Order *o = this->Coming(i.key)) {
			uint64_t have = 0;
			for (const auto &d : o->files) have += d->have;
			state.share = std::min(1.0, double(have) / double(std::max<uint64_t>(1, f.Size()))); state.text = Percent(state.share);
		} else if (x.newer) state = Say("New version", Tone::Warning);
		else if (x.here) { state = Say("Here", Tone::Good); state.icon = "Check"; }
		r.cells = {std::move(name), Say(f.maker, Tone::Dim), Say(Megabytes(f.Size()), Tone::Dim), std::move(state)};
		r.cells[2].measure = Measure::Count; r.cells[2].number = double(f.Size());
		r.buttons = {get(x, 1, false), drop(x, 2, false)};
		Ask then = ask;
		then.picked = {i.key};
		r.act = Go(then);
		table.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(table));

	return Ready();
}

} // namespace rvui
