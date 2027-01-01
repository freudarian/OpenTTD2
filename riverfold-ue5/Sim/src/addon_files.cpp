// Riverfold: files of add-ons on this computer. See addon_files.h.
#include "rv/addon_files.h"
#include "rv/safe.h"
#include <algorithm>
#include <fstream>

namespace rv {

namespace fs = std::filesystem;

static std::string Small(std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); return s; }

static bool IsLines(const std::vector<uint8_t> &b) { std::string s(b.begin(), b.end()); if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) s.erase(0, 3); for (char &c : s) if (c == '\n' || c == '\t' || c == '\r') c = ' '; return IsText(s); }

std::vector<std::string> FilesOf(const AddOn &addon)
{
	std::vector<std::string> out;
	for (const AddOn::File &f : addon.files) out.push_back(f.path);
	for (const AddOn::Block &b : addon.blocks) for (const AddOn::Line &l : b.lines) if (l.word == "picture") out.push_back(l.rest);
	std::sort(out.begin(), out.end());
	out.erase(std::unique(out.begin(), out.end()), out.end());
	return out;
}

/** Some names mean a device on Windows, whatever stands behind the dot, and a dot at the end disappears there. */
static bool SafeName(const std::string &part)
{
	if (part.empty() || part.front() == '.' || part.back() == '.') return false;
	const std::string stem = Small(part.substr(0, part.find('.')));
	for (const char *no : {"con", "prn", "aux", "nul", "conin$", "conout$"}) if (stem == no) return false;
	return !(stem.size() == 4 && (stem.compare(0, 3, "com") == 0 || stem.compare(0, 3, "lpt") == 0) && stem[3] >= '0' && stem[3] <= '9');
}
static bool SafePath(const std::string &path)
{
	if (path.empty() || path.size() > 160) return false;
	size_t from = 0;
	for (size_t i = 0; i <= path.size(); i++) {
		if (i < path.size()) {
			const char c = path[i];
			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '/')) return false;
			if (c != '/') continue;
		}
		if (!SafeName(rv::Cut(path, from, i - from))) return false;
		from = i + 1;
	}
	return Small(path) != "addon.txt";
}

bool CanBeWritten(const std::string &path) { return SafePath(path); }

/** A model may not name other files, or addresses in the internet. Everything must be inside it. */
static bool WholeModel(const std::vector<uint8_t> &b)
{
	auto number = [&](size_t at) { return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24; };
	if (b.size() < 20 || number(4) != 2 || number(8) != b.size() || number(16) != 0x4E4F534A || number(12) > b.size() - 20) return false;
	const std::string words(b.begin() + 20, b.begin() + 20 + std::ptrdiff_t(number(12)));
	/* An escaped letter could hide the word. */
	return words.find("\"uri\"") == std::string::npos && words.find("\\u") == std::string::npos;
}

std::string WhyNotFile(const std::string &path, const std::vector<uint8_t> &b)
{
	if (!SafePath(path)) return "Its name is not possible on every computer.";
	if (b.empty()) return "It is empty.";
	if (b.size() > MOST_FILE) return "It is larger than " + std::to_string(MOST_FILE >> 20) + " MB.";
	const size_t dot = path.rfind('.');
	const std::string kind = dot == std::string::npos ? "" : Small(rv::Cut(path, dot));
	auto begins = [&](std::string_view with, size_t at = 0) { return b.size() >= at + with.size() && std::equal(with.begin(), with.end(), b.begin() + std::ptrdiff_t(at), [](char a, uint8_t c) { return uint8_t(a) == c; }); };
	bool right = false;
	if (kind == ".glb") {
		if (!begins("glTF") || !WholeModel(b)) return "It is not a model with everything inside.";
		right = true;
	} else if (kind == ".png") right = begins("\x89PNG\r\n\x1a\n");
	else if (kind == ".jpg" || kind == ".jpeg") right = begins("\xff\xd8\xff");
	else if (kind == ".ogg") right = begins("OggS");
	else if (kind == ".wav") right = begins("RIFF") && begins("WAVE", 8);
	else if (kind == ".txt") right = IsLines(b);
	else return "Only .glb, .png, .jpg, .ogg, .wav and .txt can be given to others.";
	return right ? "" : "What is inside does not fit its name.";
}

/* ---------------------------------------------------------------- The disk */

static bool ReadFile(const fs::path &file, uint64_t most, std::vector<uint8_t> &out)
{
	std::error_code error;
	if (fs::symlink_status(file, error).type() != fs::file_type::regular) return false;
	const uint64_t size = fs::file_size(file, error);
	if (error || size > most) return false;
	std::ifstream in(file, std::ios::binary);
	out.resize(size_t(size));
	if (size) in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size));
	return bool(in);
}
/** The place of a path below a folder, or nothing when a link would lead somewhere else. */
static bool Below(const fs::path &folder, const std::string &path, fs::path &out)
{
	out = folder;
	size_t from = 0;
	while (from <= path.size()) {
		const size_t end = std::min(path.find('/', from), path.size());
		out /= rv::Cut(path, from, end - from);
		std::error_code error;
		if (fs::symlink_status(out, error).type() == fs::file_type::symlink) return false;
		from = end + 1;
	}
	return true;
}

std::vector<HeldAddOn> AddOnsIn(const fs::path &root)
{
	std::vector<HeldAddOn> out;
	std::error_code error;
	std::vector<uint8_t> bytes;
	for (fs::directory_iterator i(root, error), end; !error && i != end && out.size() < 1000; i.increment(error)) {
		std::error_code no;
		if (i->symlink_status(no).type() != fs::file_type::directory || !ReadFile(i->path() / "addon.txt", 4u << 20, bytes)) continue;
		out.push_back({i->path(), std::string(bytes.begin(), bytes.end())});
	}
	std::sort(out.begin(), out.end(), [](const HeldAddOn &a, const HeldAddOn &b) { return a.folder < b.folder; });
	return out;
}

static const HeldAddOn *With(const std::vector<HeldAddOn> &all, const std::string &text) { for (const HeldAddOn &h : all) if (h.text == text) return &h; return nullptr; }

std::vector<AddOnFile> StockOf(const fs::path &root, const std::vector<UsedAddOn> &used, std::vector<std::string> &left)
{
	std::vector<AddOnFile> out;
	uint64_t sum = 0;
	const std::vector<HeldAddOn> all = AddOnsIn(root);
	for (const UsedAddOn &u : used) {
		AddOn a;
		std::vector<AddOnProblem> problems;
		const HeldAddOn *held = With(all, u.text);
		if (!held || !ReadAddOn(u.text, a, problems)) continue;
		for (const std::string &path : FilesOf(a)) {
			auto bytes = std::make_shared<std::vector<uint8_t>>();
			fs::path file;
			std::string no;
			if (!SafePath(path)) no = "Its name is not possible on every computer.";
			else if (!Below(held->folder, path, file) || !ReadFile(file, MOST_FILE, *bytes)) no = "It cannot be read, or is too large.";
			else no = WhyNotFile(path, *bytes);
			if (no.empty() && (out.size() >= MOST_FILES || sum + bytes->size() > MOST_OF_FILES)) no = "All add-ons together have too many files.";
			if (!no.empty()) { left.push_back(a.key + ", " + path + ": " + no); continue; }
			sum += bytes->size();
			FileNote note{a.key, path, uint32_t(bytes->size()), secret::Sha256(bytes->data(), bytes->size())};
			out.push_back({std::move(note), std::move(bytes)});
		}
	}
	return out;
}

std::string LackingAddOn::Text() const
{
	const std::string what = "\"" + this->name + "\" (version " + std::to_string(this->version) + ")", many = std::to_string(this->paths.size()) + (this->paths.size() == 1 ? " file" : " files");
	return this->here ? "The add-on " + what + " misses " + many + " on this computer, such as " + this->paths.front() + ". What is built in is used instead."
		: "The add-on " + what + " is not on this computer. The game works, but its pictures and sounds are missing (" + many + ").";
}

std::vector<LackingAddOn> Lacking(const fs::path &root, const std::vector<UsedAddOn> &used)
{
	std::vector<LackingAddOn> out;
	if (used.empty()) return out;
	const std::vector<HeldAddOn> all = AddOnsIn(root);
	for (const UsedAddOn &u : used) {
		AddOn a;
		std::vector<AddOnProblem> problems;
		if (!ReadAddOn(u.text, a, problems)) continue;
		const HeldAddOn *held = With(all, u.text);
		LackingAddOn l{a.key, a.name.empty() ? a.key : a.name, a.version, {}, held != nullptr};
		for (const std::string &path : FilesOf(a)) {
			fs::path file;
			std::error_code error;
			if (!held || !Below(held->folder, path, file) || fs::status(file, error).type() != fs::file_type::regular) l.paths.push_back(path);
		}
		if (!l.paths.empty()) out.push_back(std::move(l));
	}
	return out;
}

/** First beside it, so that never half a file stands there. */
static bool WriteFile(const fs::path &file, const uint8_t *bytes, size_t size)
{
	fs::path fresh = file;
	fresh += ".part";
	std::error_code error;
	fs::remove(fresh, error);
	{
		std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
		out.write(reinterpret_cast<const char *>(bytes), std::streamsize(size));
		out.close();
		if (!out) { fs::remove(fresh, error); return false; }
	}
	fs::rename(fresh, file, error);
	if (!error) return true;
	fs::remove(fresh, error);
	return false;
}

/** What the game itself may put there beside the files of an add-on. A scenario among the saved games has a name with a space. */
static bool MayStandThere(const std::string &path) { return path == "addon.txt" || SafePath(path.rfind("Scenario ", 0) == 0 ? rv::Cut(path, 9) : path); }

std::string WriteBelow(const fs::path &folder, const std::string &path, const std::vector<uint8_t> &bytes)
{
	std::error_code error;
	fs::path file;
	if (!MayStandThere(path)) return "Its name is not possible on every computer.";
	if (fs::symlink_status(folder, error).type() == fs::file_type::symlink || !Below(folder, path, file)) return "Its folder leads somewhere else.";
	fs::create_directories(file.parent_path(), error);
	return WriteFile(file, bytes.data(), bytes.size()) ? "" : "It cannot be written. Perhaps the disk is full.";
}
bool ReadBelow(const fs::path &folder, const std::string &path, uint64_t most, std::vector<uint8_t> &out)
{
	fs::path file;
	return MayStandThere(path) && Below(folder, path, file) && ReadFile(file, most, out);
}

std::string PutFile(const fs::path &root, const std::string &text, const FileNote &note, const std::vector<uint8_t> &bytes)
{
	const std::string of = note.addon + ", " + note.path + ": ";
	AddOn a;
	std::vector<AddOnProblem> problems;
	if (!ReadAddOn(text, a, problems) || a.key != note.addon) return of + "It does not belong to this add-on.";
	const std::vector<std::string> names = FilesOf(a);
	if (!std::binary_search(names.begin(), names.end(), note.path)) return of + "The add-on does not know this file.";
	if (bytes.size() != note.size || !secret::Same(secret::Sha256(bytes.data(), bytes.size()), note.print)) return of + "It arrived damaged.";
	if (std::string no = WhyNotFile(note.path, bytes); !no.empty()) return of + no;

	std::error_code error;
	fs::path folder;
	const std::vector<HeldAddOn> all = AddOnsIn(root);
	if (const HeldAddOn *held = With(all, text)) folder = held->folder;
	else {
		/* Another version may be here too. The two never mix. */
		folder = root / (a.key + "-" + secret::TextOf(secret::Sha256(reinterpret_cast<const uint8_t *>(text.data()), text.size())).substr(0, 8));
		if (fs::exists(fs::symlink_status(folder, error))) return of + "There is something else in its place.";
		if (!fs::create_directories(folder, error) || !WriteFile(folder / "addon.txt", reinterpret_cast<const uint8_t *>(text.data()), text.size())) return of + "The folder of add-ons cannot be written.";
	}
	fs::path file;
	if (!Below(folder, note.path, file)) return of + "Its folder leads somewhere else.";
	if (fs::exists(fs::symlink_status(file, error))) return "";
	fs::create_directories(file.parent_path(), error);
	return WriteFile(file, bytes.data(), bytes.size()) ? "" : of + "It cannot be written. Perhaps the disk is full.";
}

} // namespace rv
