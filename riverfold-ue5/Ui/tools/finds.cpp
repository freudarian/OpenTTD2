// Riverfold: makes the folder that goes on the web, for the window "Find more". See Docs/finds.md.
//
//     rv_finds SOURCE OUT        SOURCE has a folder for each kind: addon/KEY/, scenario/KEY/, land/KEY/, music/KEY/, script/KEY/.
//
// Each of them holds the files, and about.txt with what the list says: lines such as "name Alpine valley", "version 2", "by-player".
// An add-on needs no about.txt: its own text says it all. OUT gets finds.txt and the files. What is in OUT already stays, so that older versions can still be found.
// Everything is checked in the same way as by the game of a player.
#include "rvui/finds.h"
#include "rv/paths.h"
#include "rv/save.h"
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>

using namespace rvui;
namespace fs = std::filesystem;

static std::vector<uint8_t> Bytes(const fs::path &file) { std::ifstream in(file, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
static std::string Text(const fs::path &file) { const auto b = Bytes(file); return {b.begin(), b.end()}; }
static Find::File FileOf(const std::string &path, const std::vector<uint8_t> &b) { return {b.size(), rv::secret::Sha256(b.data(), b.size()), path}; }
static int32_t Today() { const std::time_t now = std::time(nullptr); const std::tm *t = std::gmtime(&now); return t ? (t->tm_year + 1900) * 10000 + (t->tm_mon + 1) * 100 + t->tm_mday : 0; }

int main(int many, char **words)
{
	if (many != 3) { std::printf("rv_finds SOURCE OUT\n"); return 2; }
	const fs::path source = words[1], out = words[2];
	FindList list;
	std::vector<std::string> problems;
	std::error_code no;
	if (fs::exists(out / "finds.txt", no) && !ReadFinds(Text(out / "finds.txt"), list, problems)) { std::printf("The finds.txt in %s is no list.\n", words[2]); return 1; }
	if (fs::exists(source / "pages.txt", no)) { FindList pages; ReadFinds("finds 1\n" + Text(source / "pages.txt"), pages, problems); list.rules = pages.rules; list.report = pages.report; } // "rules https://..." and "report https://..."
	int bad = 0, fresh = 0;
	for (int k = 0; k < int(FindKind::COUNT); k++) {
		std::vector<fs::path> folders;
		for (fs::directory_iterator i(source / WordOf(FindKind(k)), no), end; !no && i != end; i.increment(no)) if (i->is_directory()) folders.push_back(i->path());
		no.clear();
		std::sort(folders.begin(), folders.end());
		for (const fs::path &folder : folders) {
			Find f;
			f.kind = FindKind(k); f.key = rv::NameOfPath(folder); f.day = Today();
			std::vector<std::vector<uint8_t>> bytes;
			auto add = [&](const std::string &path) { bytes.push_back(Bytes(folder / path)); f.files.push_back(FileOf(path, bytes.back())); };
			/* What the list says of it. */
			std::istringstream lines(Text(folder / "about.txt"));
			for (std::string line; std::getline(lines, line);) {
				if (line.rfind("version ", 0) == 0) f.version = int32_t(rv::NumberIn(line.substr(8), 0));
				else if (line.rfind("name ", 0) == 0) f.name = line.substr(5);
				else if (line.rfind("maker ", 0) == 0) f.maker = line.substr(6);
				else if (line.rfind("license ", 0) == 0) f.license = line.substr(8);
				else if (line.rfind("about ", 0) == 0) f.about = line.substr(6);
				else if (line.rfind("day ", 0) == 0) f.day = int32_t(rv::NumberIn(line.substr(4), 0));
				else if (line.rfind("game ", 0) == 0) f.game = int32_t(rv::NumberIn(line.substr(5), 0));
				else if (line == "by-player") f.player = true;
			}
			if (f.kind == FindKind::AddOn) {
				rv::AddOn a;
				std::vector<rv::AddOnProblem> wrong;
				add("addon.txt");
				if (!ReadAddOn(Text(folder / "addon.txt"), a, wrong)) { std::printf("%s: %s\n", f.key.c_str(), wrong.empty() ? "no add-on" : wrong[0].text.c_str()); bad++; continue; }
				f.key = a.key; f.version = a.version; f.name = a.name.empty() ? a.key : a.name; f.maker = a.maker; f.license = a.license; f.about = a.about; f.needs = a.needs;
				for (const std::string &path : FilesOf(a)) add(path);
			} else {
				std::vector<std::string> names;
				for (fs::directory_iterator i(folder, no), end; !no && i != end; i.increment(no)) if (const std::string n = rv::NameOfPath(i->path()); n != "about.txt" && n != "picture.png") names.push_back(n);
				std::sort(names.begin(), names.end());
				for (const std::string &n : names) add(n);
				if (f.kind == FindKind::Scenario && !bytes.empty()) { rv::SaveCard card; std::string why; if (ReadCard(bytes[0], card, why)) f.game = int32_t(card.version); }
			}
			if (fs::exists(folder / "picture.png", no)) f.picture = FileOf("picture.png", Bytes(folder / "picture.png"));
			if (std::any_of(list.all.begin(), list.all.end(), [&](const Find &old) { return old.Id() == f.Id() && old.version == f.version; })) { std::printf("%s %d is there already. A change needs a higher version.\n", f.key.c_str(), f.version); continue; }
			if (const std::string why = bytes.empty() ? "It has no files." : WhyNotFind(f, bytes); !why.empty()) { std::printf("%s: %s\n", f.key.c_str(), why.c_str()); bad++; continue; }
			bool written = true;
			for (size_t i = 0; i < bytes.size(); i++) if (const std::string why = rv::WriteBelow(out / f.Folder(), f.files[i].path, bytes[i]); !why.empty()) { std::printf("%s, %s: %s\n", f.key.c_str(), f.files[i].path.c_str(), why.c_str()); written = false; }
			if (f.picture) written &= rv::WriteBelow(out / f.Folder(), f.picture->path, Bytes(folder / "picture.png")).empty();
			if (!written) { bad++; continue; }
			std::printf("%s %d, %llu bytes\n", f.key.c_str(), f.version, static_cast<unsigned long long>(f.Size()));
			list.all.push_back(std::move(f));
			fresh++;
		}
	}
	const std::string text = TextOf(list);
	FindList again;
	problems.clear();
	if (!ReadFinds(text, again, problems) || again.all.size() != list.all.size() || !rv::WriteBelow(out, "finds.txt", {text.begin(), text.end()}).empty()) { std::printf("The list could not be written. %s\n", problems.empty() ? "" : problems[0].c_str()); return 1; }
	std::printf("%d new, %d in all, %d refused\n", fresh, int(list.all.size()), bad);
	return bad != 0;
}
