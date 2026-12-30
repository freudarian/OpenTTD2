// Riverfold: the player's own files. See rvui/files.h.
#include "rvui/files.h"
#include "rv/archive.h"
#include <algorithm>
#include <fstream>

namespace rvui {

namespace fs = std::filesystem;

static std::string NameIn(const fs::path &file) { const auto name = file.filename().u8string(); return std::string(name.begin(), name.end()); }

std::vector<fs::path> FilesIn(const fs::path &folder, const std::string &kind)
{
	struct Found { fs::file_time_type when; std::string name; fs::path path; };
	std::vector<Found> found;
	std::error_code error;
	int looked = 0;
	if (!folder.empty()) for (fs::directory_iterator i(folder, error), end; !error && i != end && looked < 5000; i.increment(error), looked++) {
		std::error_code no;
		if (!fs::is_regular_file(i->path(), no) || no) continue;
		Found f{fs::last_write_time(i->path(), no), "", i->path()};
		try { f.name = NameIn(i->path()); } catch (const std::exception &) { continue; } // Windows allows names that are no text.
		std::string ending = f.name.size() > kind.size() + 1 ? f.name.substr(f.name.size() - kind.size() - 1) : "";
		for (char &c : ending) if (c >= 'A' && c <= 'Z') c = char(c + 32);
		if (ending == "." + kind && rv::IsText(f.name)) found.push_back(std::move(f));
	}
	std::sort(found.begin(), found.end(), [](const Found &a, const Found &b) { return a.when != b.when ? a.when > b.when : a.name < b.name; });
	if (found.size() > FILES_SHOWN) found.resize(FILES_SHOWN);
	std::vector<fs::path> out;
	for (Found &f : found) out.push_back(std::move(f.path));
	return out;
}

Input WithFiles(Input question, const std::vector<fs::path> &files)
{
	question.options.clear();
	for (size_t i = 0; i < files.size(); i++) {
		Option o;
		o.value = int64_t(i);
		o.text = rv::ShortText(NameIn(files[i]), 60);
		std::error_code no;
		if (fs::file_size(files[i], no) > FILE_BYTES || no) { o.enabled = false; o.why = "This file is too large."; }
		question.options.push_back(std::move(o));
	}
	return question;
}

std::string ReadFile(const fs::path &file, std::string &out)
{
	std::error_code no;
	const uintmax_t size = fs::file_size(file, no);
	if (no) return "This file cannot be read.";
	if (size > FILE_BYTES) return "This file is too large.";
	std::string all(size_t(size), '\0');
	std::ifstream in(file, std::ios::binary);
	in.read(all.data(), std::streamsize(all.size()));
	if (!in || size_t(in.gcount()) != all.size()) return "This file cannot be read.";
	out = std::move(all);
	return "";
}

} // namespace rvui
