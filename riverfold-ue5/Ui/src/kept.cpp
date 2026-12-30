// Riverfold: designs and faces in small files of the player. See rvui/kept.h.
#include "rvui/kept.h"
#include "rvui/tools.h"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace rvui {

using namespace rv;
namespace fs = std::filesystem;

std::string FileFor(const std::string &kind, const std::string &name)
{
	/* Letters and digits for people, and a number of the whole name, because "A/B" and "A:B" are two names. */
	std::string out;
	uint32_t sum = 2166136261u;
	for (const char c : name) sum = (sum ^ uint8_t(c)) * 16777619u;
	for (const char c : name) {
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) out += c; else if (!out.empty() && out.back() != '-') out += '-';
		if (out.size() >= 40) break;
	}
	return kind + "-" + out + (out.empty() || out.back() == '-' ? "" : "-") + std::to_string(sum) + ".txt";
}

bool WriteBeside(const fs::path &file, const std::string &text)
{
	std::error_code no;
	fs::create_directories(file.parent_path(), no);
	fs::path beside = file;
	beside += ".new";
	{
		std::ofstream out(beside, std::ios::binary | std::ios::trunc);
		out.write(text.data(), std::streamsize(text.size()));
		out.close();
		if (!out) { fs::remove(beside, no); return false; }
	}
	fs::rename(beside, file, no);
	if (!no) return true;
	std::error_code more;
	fs::remove(beside, more);
	return false;
}

/** A name on one line, that can be drawn. */
static bool Plain(const std::string &name)
{
	return !name.empty() && name.size() <= 60 && name.find_first_not_of(' ') != std::string::npos && IsText(name);
}

std::string TextOf(const Album::Portrait &face)
{
	std::string out = "face";
	for (const uint8_t part : face.parts) out += " " + std::to_string(part);
	return out + " " + face.name;
}
std::optional<Album::Portrait> FaceFrom(const std::string &text)
{
	std::istringstream in(text);
	std::string word;
	Album::Portrait out;
	if (!(in >> word) || word != "face") return {};
	for (uint8_t &part : out.parts) { int v = -1; if (!(in >> v) || v < 0 || v > 255) return {}; part = uint8_t(v); }
	in.get();
	std::getline(in, out.name);
	while (!out.name.empty() && out.name.back() == '\r') out.name.pop_back();
	if (!Plain(out.name)) return {};
	return out;
}

/** A design with something in it. Without that, any file with one short line would be a design. */
static std::optional<Design> DesignIn(const std::string &text)
{
	auto design = DesignFrom(text);
	if (design && (!Plain(design->name) || (design->left.empty() && design->right.empty()))) return {};
	return design;
}

static const auto BY_NAME = [](const auto &a, const auto &b) { return a.name < b.name; };

std::shared_ptr<const Album> ReadKept(const fs::path &folder)
{
	auto all = std::make_shared<Album>();
	std::error_code error;
	int looked = 0;
	if (!folder.empty()) for (fs::directory_iterator i(folder, error), end; !error && i != end && looked < 5000; i.increment(error), looked++) {
		std::error_code no;
		if (i->path().extension() != ".txt" || !fs::is_regular_file(i->path(), no) || no || fs::file_size(i->path(), no) > 65536 || no) continue;
		std::ifstream in(i->path(), std::ios::binary);
		std::stringstream bytes;
		bytes << in.rdbuf();
		const std::string text = bytes.str();
		if (auto face = FaceFrom(text)) { if (all->faces.size() < Album::MOST) all->faces.push_back(std::move(*face)); }
		else if (auto design = DesignIn(text); design && all->designs.size() < Album::MOST) all->designs.push_back(std::move(*design));
	}
	/* Two files with one name, because the player copied one: the first counts. */
	auto tidy = [](auto &list) { std::stable_sort(list.begin(), list.end(), BY_NAME); list.erase(std::unique(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.name == b.name; }), list.end()); };
	tidy(all->designs); tidy(all->faces);
	return all;
}

/** Puts one in the place of the one with its name, or takes that away. */
template <class T> static void Change(std::vector<T> &list, const std::string &name, std::optional<T> now)
{
	std::erase_if(list, [&](const T &x) { return x.name == name; });
	if (now) list.insert(std::upper_bound(list.begin(), list.end(), *now, BY_NAME), std::move(*now));
}

std::string KeepThing(std::shared_ptr<const Album> &all, const fs::path &folder, const struct Keep &keep)
{
	const bool face = keep.what == Keep::What::Face;
	if (!face && keep.what != Keep::What::Design) return "This cannot be kept.";
	if (!Plain(keep.name)) return "This name cannot be used.";
	auto next = std::make_shared<Album>(all ? *all : Album{});
	std::optional<Album::Portrait> person;
	std::optional<Design> design;
	if (!keep.text.empty()) {
		if (face) person = FaceFrom(keep.text); else design = DesignIn(keep.text);
		if (face ? !person || person->name != keep.name : !design || design->name != keep.name) return "This name cannot be used.";
	}
	if (face) Change(next->faces, keep.name, person); else Change(next->designs, keep.name, design);
	if (next->faces.size() > Album::MOST || next->designs.size() > Album::MOST) return "There are too many already. Throw one away first.";
	const fs::path file = folder / FileFor(face ? "face" : "design", keep.name);
	if (!keep.text.empty()) { if (!WriteBeside(file, keep.text)) return "It cannot be written on this computer."; }
	else {
		std::error_code no;
		fs::remove(file, no);
		if (no) return "It cannot be thrown away on this computer.";
	}
	all = std::move(next);
	return "";
}

} // namespace rvui
