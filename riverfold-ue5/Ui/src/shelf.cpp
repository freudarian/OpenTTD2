// Riverfold: the shelf on the disk. See shelf.h.
#include "rvui/shelf.h"
#include "rvui/kept.h"
#include "rv/addon_files.h"
#include "rv/paths.h"
#include "rv/sound.h"
#include "rv/safe.h"
#include <algorithm>
#include <fstream>

namespace rvui {

using namespace rv;
namespace fs = std::filesystem;

static constexpr uint64_t LARGEST = 4u << 20;
static constexpr size_t MOST_LANGUAGES = 200, MOST_LISTS = 200;

static bool ReadText(const fs::path &file, std::string &out)
{
	std::error_code no;
	const uint64_t size = fs::is_regular_file(file, no) ? uint64_t(fs::file_size(file, no)) : LARGEST + 1;
	if (no || size > LARGEST) return false;
	std::ifstream in(file, std::ios::binary);
	out.resize(size_t(size));
	return bool(in) && (size == 0 || bool(in.read(out.data(), std::streamsize(size))));
}
static std::string NameOf(const fs::path &file) { const std::string name = NameOfPath(file); return name.empty() ? "A file whose name is no text" : name; }

/** The .txt files of a folder, in the order of their names, so that every start gives the same. */
static std::vector<fs::path> TextsIn(const fs::path &folder)
{
	std::vector<fs::path> out;
	std::error_code error;
	if (folder.empty()) return out;
	for (fs::directory_iterator i(folder, error), end; !error && i != end && out.size() < 1000; i.increment(error)) if (i->path().extension() == ".txt") out.push_back(i->path());
	std::sort(out.begin(), out.end());
	return out;
}

/** Adds a translation to the language that it belongs to. */
static void AddLanguage(Shelf &shelf, const std::string &text, const std::string &key, const std::string &from, std::vector<std::string> &problems)
{
	std::vector<Language::Problem> wrong;
	Language alone;
	alone.Read(text, wrong);
	/* A sentence with a fault is left out. All others work. */
	if (!wrong.empty()) problems.push_back(from + ", line " + std::to_string(wrong[0].line) + ": " + wrong[0].text + (wrong.size() > 1 ? " And " + std::to_string(wrong.size() - 1) + " more." : ""));
	if (alone.key.empty()) alone.key = key;
	if (alone.key.empty() || !alone.Size()) { problems.push_back(from + ": this is not a translation."); return; }
	if (alone.key == "en") return; // That is what the rules speak.
	for (Language &l : shelf.languages) if (l.key == alone.key) { std::vector<Language::Problem> same; l.Read(text, same); if (l.name.empty()) l.name = alone.name; return; }
	if (shelf.languages.size() < MOST_LANGUAGES) shelf.languages.push_back(std::move(alone));
}

Shelf ReadShelf(const ShelfPlaces &places, std::vector<std::string> &problems)
{
	Shelf shelf;
	std::string text;
	/* The game's own translations first: an add-on may say something better, but it has to come after. */
	for (const fs::path &file : TextsIn(places.languages)) {
		const std::string name = NameOf(file);
		if (ReadText(file, text)) AddLanguage(shelf, text, name.substr(0, name.size() - 4), name, problems); else problems.push_back(name + ": it cannot be read, or is too large.");
	}
	for (const fs::path &root : places.addons) for (HeldAddOn &held : root.empty() ? std::vector<HeldAddOn>() : AddOnsIn(root)) {
		if (std::find(shelf.addons.begin(), shelf.addons.end(), held.text) != shelf.addons.end()) continue;
		AddOn addon;
		std::vector<AddOnProblem> wrong;
		if (ReadAddOn(held.text, addon, wrong)) for (const AddOn::File &f : addon.files) if (f.kind == "language") {
			const std::string from = addon.key + "/" + f.path;
			if (!ReadText(held.folder / PathOfText(f.path), text)) { problems.push_back(from + ": it cannot be read, or is too large."); continue; }
			if (const std::string why = WhyNotFile(f.path, std::vector<uint8_t>(text.begin(), text.end())); !why.empty()) { problems.push_back(from + ": " + why); continue; }
			AddLanguage(shelf, text, f.key, from, problems);
		}
		shelf.addons.push_back(std::move(held.text)); // Also one with a fault: the window says what is wrong with it.
	}
	std::sort(shelf.languages.begin(), shelf.languages.end(), [](const Language &a, const Language &b) { return a.key < b.key; });
	for (const fs::path &file : TextsIn(places.lists)) {
		Preset p;
		if (ReadText(file, text) && ReadPreset(text, p) && !p.name.empty()) { if (shelf.presets.size() < MOST_LISTS) shelf.presets.push_back(std::move(p)); }
		else problems.push_back(NameOf(file) + ": this is not a list of add-ons.");
	}
	return shelf;
}

std::string KeepList(Shelf &shelf, const fs::path &lists, const struct Keep &keep)
{
	Preset p;
	if (keep.name.find_first_not_of(' ') == std::string::npos) return "The list needs a name.";
	if (keep.what != rvui::Keep::What::AddOnList || !ReadPreset(keep.text, p)) return "This name cannot be used for a list."; // Too long, for example.
	if (!WriteBeside(lists / FileFor("list", p.name), keep.text)) return "The list cannot be written on this computer.";
	for (Preset &old : shelf.presets) if (old.name == p.name) { old = std::move(p); return ""; }
	shelf.presets.push_back(std::move(p));
	return "";
}

uint32_t TongueOf(const Shelf &shelf, const std::string &key)
{
	if (!key.empty()) for (size_t i = 0; i < shelf.languages.size(); i++) if (shelf.languages[i].key == key) return uint32_t(i) + 1;
	return 0;
}
std::string KeyOfTongue(const Shelf &shelf, uint32_t about) { return about && about <= shelf.languages.size() ? shelf.languages[about - 1].key : std::string(); }

int32_t DrawnAs(const Catalog &goods, Good kind, int32_t number)
{
	const std::vector<Origin> &from = goods.from[size_t(kind)];
	if (number < 0 || size_t(number) >= from.size()) return 0;
	const size_t like = std::min(size_t(std::max(0, from[size_t(number)].like)), from.size() - 1);
	/* In an old game the newer built-in models stand behind those of the add-ons, and the pictures are counted without add-ons. */
	const bool moves = kind == Good::Train || kind == Good::Road || kind == Good::Ship || kind == Good::Aircraft;
	return int32_t(like) - (moves ? int32_t(std::count_if(from.begin(), from.begin() + std::ptrdiff_t(like), [](const Origin &o) { return o.addon >= 0; })) : 0);
}

/** What matters for the picture of a vehicle: what it carries, what it needs, and how long it is. */
static std::array<int, 4> ShapeOf(const TrainModel &m) { return {m.engine, int(m.needs), int(m.load), m.partner >= 0}; }
static std::array<int, 4> ShapeOf(const RoadModel &m) { return {m.tram, m.load == Cargo::People, m.load == Cargo::Mail, m.joint > 0}; }
static std::array<int, 4> ShapeOf(const ShipModel &m) { return {int(m.load), m.load == Cargo::People, 0, 0}; }
static std::array<int, 4> ShapeOf(const PlaneModel &m) { return {m.Rises(), m.load == Cargo::Goods, 0, 0}; }
template <class M> static int32_t LikeIt(const Catalog &goods, Good kind, const std::vector<M> &all, int32_t number, int32_t end)
{
	const M &m = all[size_t(number)];
	int32_t best = 0, least = INT32_MAX;
	for (size_t i = 0; i < all.size(); i++) {
		if (goods.from[size_t(kind)][i].addon >= 0) continue;
		const int32_t drawn = DrawnAs(goods, kind, int32_t(i));
		if (drawn >= end || !(all[i].climates & m.climates)) continue;
		const auto a = ShapeOf(all[i]), b = ShapeOf(m);
		int32_t far = std::abs(all[i].length - m.length);
		for (size_t k = 0; k < a.size(); k++) far += a[k] != b[k] ? 4000 >> k : 0;
		if (far < least) { least = far; best = drawn; }
	}
	return best;
}
int32_t DrawnAs(const Catalog &goods, Good kind, int32_t number, int32_t end)
{
	const int32_t drawn = DrawnAs(goods, kind, number);
	if (drawn < end || number < 0 || size_t(number) >= goods.from[size_t(kind)].size()) return drawn;
	return kind == Good::Train ? LikeIt(goods, kind, goods.trains, number, end) : kind == Good::Road ? LikeIt(goods, kind, goods.roads, number, end)
		: kind == Good::Ship ? LikeIt(goods, kind, goods.ships, number, end) : kind == Good::Aircraft ? LikeIt(goods, kind, goods.planes, number, end) : drawn;
}

Livery LiveryOf(Good kind, int32_t model)
{
	const size_t n = size_t(model);
	if (kind == Good::Train && n < TrainModels().size()) {
		const TrainModel &m = TrainModels()[n];
		if (!m.engine) return m.load == Cargo::People ? Livery::Coach : Livery::Wagon;
		const Sound voice = VoiceOf(m);
		return voice == Sound::Steam ? Livery::Steam : voice == Sound::Diesel ? Livery::Diesel : Livery::Electric;
	}
	if (kind == Good::Road && n < RoadModels().size()) { const RoadModel &m = RoadModels()[n]; return m.tram ? Livery::Tram : m.load == Cargo::People ? Livery::Bus : Livery::Truck; }
	return kind == Good::Ship ? Livery::Ship : kind == Good::Aircraft ? Livery::Aircraft : Livery::COUNT;
}

std::string ForMac(std::string text)
{
	for (const auto &[from, to] : std::initializer_list<std::pair<std::string_view, std::string_view>>{{"Alt + F4", "Cmd + Q"}, {"Ctrl", "Cmd"}, {"Alt +", "Option +"}, {"Shift or Alt", "Shift or Option"}})
		for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) text.replace(at, from.size(), to);
	return text;
}

const std::string &Speaker::Say(const std::string &english)
{
	if (this->English()) return english;
	if (const auto known = this->said.find(english); known != this->said.end()) return known->second;
	if (this->said.size() >= MOST) this->said.clear();
	std::string text = this->language ? this->language->Say(english) : english;
	return this->said.emplace(english, ON_MAC ? ForMac(std::move(text)) : std::move(text)).first->second;
}

} // namespace rvui
