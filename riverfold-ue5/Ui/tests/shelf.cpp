// Riverfold: tests of the shelf on the disk, and of texts in another language.
#include "look.h"
#include "rvui/kept.h"
#include "rvui/tools.h"
#include "rvui/shelf.h"
#include "rvui/style.h"

namespace fs = std::filesystem;
using rvui::Shelf; using rvui::ShelfPlaces; using rvui::Sheet; using rvui::Window; using rvui::Speaker; using rvui::Taste;
using UiAsk = rvui::Ask;

static int faults = 0;
[[maybe_unused]] static void Must(bool good, const std::string &what) { if (!good) { faults++; std::printf("FAILED: %s\n", what.c_str()); } }
static void Put(const fs::path &file, const std::string &text) { fs::create_directories(file.parent_path()); std::ofstream(file, std::ios::binary) << text; }

struct Corner {
	fs::path root;
	explicit Corner(const char *part) : root(fs::temp_directory_path() / (std::string("rv-shelf-") + part)) { fs::remove_all(root); fs::create_directories(root); }
	~Corner() { std::error_code no; fs::remove_all(root, no); }
	ShelfPlaces All() const { return {{root / "mine", fs::path(EXAMPLES) / "AddOns"}, root / "languages", root / "lists"}; }
};

static void Read()
{
	Corner at("read");
	std::vector<std::string> wrong;
	/* Nothing there at all, except the example. */
	Shelf shelf = ReadShelf(at.All(), wrong);
	Must(wrong.empty(), "no problems: " + (wrong.empty() ? "" : wrong[0]));
	Must(shelf.addons.size() == 2 && shelf.languages.size() == 1 && shelf.presets.empty(), "the two examples are found");
	Must(TongueOf(shelf, "nl") == 1 && TongueOf(shelf, "") == 0 && TongueOf(shelf, "xx") == 0 && KeyOfTongue(shelf, 1) == "nl" && KeyOfTongue(shelf, 0).empty() && KeyOfTongue(shelf, 9).empty(), "a language is found by its key");
	/* The same add-on twice, one with a fault, a language of the game, one that adds to it, and things that are no languages. */
	fs::create_directories(at.root / "mine");
	fs::copy(fs::path(EXAMPLES) / "AddOns" / "alpine-valley", at.root / "mine" / "valley", fs::copy_options::recursive);
	Put(at.root / "mine" / "broken" / "addon.txt", "addon broken\nname Broken\nthis is no word\n");
	Put(at.root / "mine" / "words" / "addon.txt", "addon words\nname Words\nmaker Me\nlicense CC0\nversion 1\nfile language fr fr.txt\nfile language de no/such.txt\n");
	Put(at.root / "mine" / "words" / "fr.txt", "language fr\nname Francais\nen Map\nto Carte\n");
	Put(at.root / "languages" / "nl.txt", "\xEF\xBB\xBFlanguage nl\r\nname Nederlands\r\nen Map\r\nto Kaart\r\nen Covered bridge\r\nto Iets anders\r\n");
	Put(at.root / "languages" / "de.txt", "name Deutsch\nen Map\nto Karte\nen {1}{2} wrong\nto x\n"); // Its key comes from the name of the file.
	Put(at.root / "languages" / "en.txt", "language en\nen Map\nto Chart\n");
	Put(at.root / "languages" / "notes.txt", "Hello.\n");
	Put(at.root / "languages" / "how.md", "Hello.\n");
	wrong.clear();
	shelf = ReadShelf(at.All(), wrong);
	Must(shelf.addons.size() == 4, "four add-ons, and the same one only once: " + std::to_string(shelf.addons.size()));
	for (const std::string &w : wrong) std::printf("  %s\n", w.c_str());
	for (const std::string &text : shelf.addons) { rv::AddOn a; std::vector<rv::AddOnProblem> bad; if (!ReadAddOn(text, a, bad)) std::printf("  %s: %s\n", a.key.c_str(), bad.empty() ? "" : bad[0].text.c_str()); }
	if (shelf.languages.size() != 3) { Must(false, "three languages: " + std::to_string(shelf.languages.size())); return; }
	Must(shelf.languages.size() == 3 && shelf.languages[0].key == "de" && shelf.languages[1].key == "fr" && shelf.languages[2].key == "nl", "three languages in the order of their keys");
	Must(shelf.languages[2].Say("Map") == "Kaart" && shelf.languages[2].Say("Covered bridge") == "Overdekte brug", "an add-on adds to the language of the game");
	Must(shelf.languages[0].Say("Map") == "Karte", "one wrong sentence does not take the others away");
	Must(wrong.size() == 4, "the faults are told: " + std::to_string(wrong.size()));
	UiAsk ask; ask.window = Window::Languages; ask.count = 20; ask.about = TongueOf(shelf, "nl");
	const Sheet sheet = Make(shelf, ask);
	Must(!sheet.gone && sheet.parts[0].rows.size() == 4 && sheet.parts[0].rows[3].picked, "the window shows them, and the chosen one");
}

static void Lists()
{
	Corner at("lists");
	std::vector<std::string> wrong;
	Shelf shelf = ReadShelf(at.All(), wrong);
	UiAsk ask; ask.window = Window::AddOns; ask.count = 20; ask.picked = {0}; ask.filter = {0, 0, 150};
	auto keep = [&](const std::string &name) { rv::Preset p = PresetOf(shelf, ask, name); return KeepList(shelf, at.root / "lists", {rvui::Keep::What::AddOnList, name, WritePreset(p)}); };
	Must(keep("Alps / one").empty() && keep("Alps : one").empty() && keep("\xC3\x89t\xC3\xA9").empty() && keep(std::string(60, 'x')).empty(), "lists are kept");
	Must(!keep("").empty() && !keep("   ").empty() && !keep(std::string(61, 'x')).empty() && !keep("two\nlines").empty(), "not without a good name");
	Must(shelf.presets.size() == 4, "all in the shelf at once");
	ask.filter = {0, 0, 80};
	Must(keep("Alps / one").empty() && shelf.presets.size() == 4, "the same name replaces");
	wrong.clear();
	const Shelf again = ReadShelf(at.All(), wrong);
	Must(wrong.empty() && again.presets.size() == 4, "all are there after a new start");
	int found = 0;
	for (const rv::Preset &p : again.presets) if (p.name == "Alps / one") { found++; Must(p.items.size() == 1 && p.items[0].chosen.at("cost") == 80, "with the newest choice"); }
	Must(found == 1, "once");
	for (const auto &f : fs::directory_iterator(at.root / "lists")) Must(f.path().extension() == ".txt", "nothing else stays there");
	Put(at.root / "file", "");
	Must(!KeepList(shelf, at.root / "file" / "lists", {rvui::Keep::What::AddOnList, "a", WritePreset(PresetOf(shelf, ask, "a"))}).empty(), "a folder that cannot be made is told");
}

/** What the player had the last time, also when the add-ons stand in another order now. */
static void Choice()
{
	Corner at("choice");
	std::vector<std::string> wrong;
	Shelf shelf = ReadShelf(at.All(), wrong);
	UiAsk ask; ask.window = Window::AddOns; ask.count = 20; ask.picked = {0}; ask.filter = {0, 1, 0};
	const std::string kept = WritePreset(PresetOf(shelf, ask, "last"));
	Put(at.root / "mine" / "a" / "addon.txt", "addon other\nname Other\nmaker Me\nlicense CC0\nversion 1\n");
	shelf = ReadShelf(at.All(), wrong);
	Must(shelf.addons.size() == 3, "a new one stands before them");
	rv::Preset p;
	Must(ReadPreset(kept, p), "it can be read again");
	Must(!ReadPreset(WritePreset(PresetOf(shelf, ask, "")), p), "a list without a name cannot: so it needs one in the settings file");
	Must(ReadPreset(kept, p), "still");
	UiAsk fresh; fresh.window = Window::AddOns; fresh.count = 20;
	fresh = Chosen(shelf, fresh, p);
	Must(fresh.picked == std::vector<uint64_t>{1}, "the same add-on at its new place");
	const std::vector<rv::UsedAddOn> used = ChosenOf(shelf, fresh);
	std::vector<rv::AddOnProblem> bad;
	Must(used.size() == 1 && used[0].chosen.at("dairy") == 0 && UseAddOns(used, bad), "with its option, and the rules take it");
	/* What Unreal draws for each of them: always a built-in one. */
	for (size_t kind = 0; kind < size_t(rv::Good::COUNT); kind++) if (rv::Good(kind) != rv::Good::Names) for (const rv::Origin &o : rv::Goods().from[kind]) Must(o.like >= 0 && size_t(o.like) < rv::Goods().from[kind].size() && rv::Goods().from[kind][size_t(o.like)].addon < 0, "it is like a built-in one");
	Must(UseAddOns({}, bad), "and without again");
	/* The same in a game from a time with fewer models: every built-in one is drawn as itself, and one of the add-on as the one that it is like. */
	const std::unique_ptr<rv::Catalog> plain = MakeCatalog({}, bad);
	auto many = [&](rv::Good kind) { return int32_t(plain->from[size_t(kind)].size()); };
	const rv::Catalog::Counts old{many(rv::Good::Train) - 9, many(rv::Good::Road) - 5, many(rv::Good::Ship) - 3, many(rv::Good::Aircraft) - 1};
	for (const rv::Catalog::Counts *own : {(const rv::Catalog::Counts *)nullptr, &old}) {
		const std::unique_ptr<rv::Catalog> game = MakeCatalog(used, bad, own);
		if (!game) { Must(false, "an old game: " + (bad.empty() ? "" : bad[0].text)); continue; }
		int added = 0, moved = 0;
		for (size_t kind = 0; kind < size_t(rv::Good::COUNT); kind++) if (rv::Good(kind) != rv::Good::Names) for (size_t i = 0; i < game->from[kind].size(); i++) {
			const rv::Origin &o = game->from[kind][i];
			if (o.key.empty()) continue;
			const int32_t drawn = rvui::DrawnAs(*game, rv::Good(kind), int32_t(i));
			const std::string &as = plain->from[kind][size_t(drawn)].key, &want = o.addon >= 0 ? game->from[kind][size_t(o.like)].key : o.key;
			Must(as == want, o.key + " is drawn as " + as);
			added += o.addon >= 0; moved += o.addon < 0 && drawn != int32_t(i);
		}
		Must(added >= 10 && (moved > 0) == (own != nullptr), "both kinds were there: " + std::to_string(added) + ", " + std::to_string(moved));
	}
	/* Without a picture of their own the newer ones look like an older one that carries the same. */
	auto looks = [&](rv::Good kind, const auto &all, const char *name, int32_t end, const char *want) {
		for (size_t i = 0; i < all.size(); i++) if (!std::strcmp(all[i].name, name)) {
			const int32_t as = rvui::DrawnAs(*plain, kind, int32_t(i), end);
			Must(!std::strcmp(all[size_t(as)].name, want), std::string(name) + " looks like " + all[size_t(as)].name);
			return;
		}
		Must(false, std::string("there is no ") + name);
	};
	looks(rv::Good::Aircraft, plain->planes, "Toucan", 17, "Mastodon");
	looks(rv::Good::Aircraft, plain->planes, "Hummingbird", 17, "Hoverfly");
	looks(rv::Good::Road, plain->roads, "Rowan", 28, "Silver birch");
	looks(rv::Good::Road, plain->roads, "Musk ox", 28, "Mammoth");
	looks(rv::Good::Road, plain->roads, "Silkworm", 28, "Swallowtail");
	looks(rv::Good::Ship, plain->ships, "Marlin", 5, "Beaver");
	looks(rv::Good::Train, plain->trains, "Arrow coach", 64, "Panorama coach");
	Must(rvui::DrawnAs(*plain, rv::Good::Road, -1) == 0 && rvui::DrawnAs(*plain, rv::Good::Road, 100000) == 0, "strange numbers");
	/* Every colour of the company window belongs to something that can be bought. */
	std::set<rv::Livery> worn;
	for (const rv::Good kind : {rv::Good::Train, rv::Good::Road, rv::Good::Ship, rv::Good::Aircraft}) for (size_t i = 0; i < plain->from[size_t(kind)].size(); i++) worn.insert(rvui::LiveryOf(kind, int32_t(i)));
	Must(worn.size() == size_t(rv::Livery::COUNT) && !worn.count(rv::Livery::COUNT), "a colour for each kind of vehicle");
}

static void Speak()
{
	Speaker speaker;
	const std::string map = "Map";
	Must(rvui::ForMac("Ctrl + Shift + H, Alt + One, Alt + F4, Altona") == "Cmd + Shift + H, Option + One, Cmd + Q, Altona", "the names of keys on a Mac");
	Must(speaker.English() && &speaker.Say(map) == &map, "English costs nothing");
	auto language = std::make_shared<rv::Language>();
	std::vector<rv::Language::Problem> wrong;
	language->Read("language nl\nname Nederlands\nen Map\nto Kaart\nen {1} to {2} of {3}   (turn the wheel for more)\nto {1} tot {2} van {3}   (draai het wiel voor meer)\nen This costs {1}.\nto Dit kost {1}.\n", wrong);
	Must(wrong.empty(), "it can be read");
	speaker.Use(language);
	Must(!speaker.English() && speaker.Say("Map") == "Kaart" && speaker.Say("Map") == "Kaart" && speaker.Size() == 1, "it remembers");
	Must(speaker.Say("1 to 12 of 40   (turn the wheel for more)") == "1 tot 12 van 40   (draai het wiel voor meer)", "gaps");
	Must(speaker.Say("Riverton") == "Riverton" && speaker.Say("").empty(), "what is not known stays");
	Taste taste; taste.style.sign = "\xE2\x82\xAC";
	Must(speaker.Say(Written(taste.style, "This costs $ 1,250.")) == "Dit kost \xE2\x82\xAC 1,250.", "first the style, then the language: " + speaker.Say(Written(taste.style, "This costs $ 1,250.")));
	for (int i = 0; i < 20000; i++) if (speaker.Say("This costs $ " + std::to_string(i) + ".") != "Dit kost $ " + std::to_string(i) + ".") { Must(false, "every number"); break; }
	Must(speaker.Size() <= Speaker::MOST, "it does not grow for ever");
	speaker.Use(nullptr);
	Must(speaker.Say("Map") == "Map" && speaker.Size() == 0, "back to English");
}

static void Things()
{
	using namespace rvui;
	Corner at("things");
	const auto folder = at.root / "kept";
	std::shared_ptr<const Album> all = ReadKept(folder);
	Must(all && all->faces.empty() && all->designs.empty(), "nothing at first");
	Album::Portrait p;
	for (size_t i = 0; i < p.parts.size(); i++) p.parts[i] = uint8_t(i * 25);
	auto face = [&](const std::string &name) { p.name = name; return KeepThing(all, folder, {rvui::Keep::What::Face, name, TextOf(p)}); };
	Must(face("Zoë").empty() && face("A/B").empty() && face("A:B").empty() && face("Anna").empty() && all->faces.size() == 4 && all->faces[0].name == "A/B", "faces with many names, in order");
	Must(!face("").empty() && !face("  ").empty() && !face("two\nlines").empty() && all->faces.size() == 4, "but no name that cannot be drawn");
	rv::Design d = rv::OwnDesigns().at(0);
	d.name = "My lane";
	Must(KeepThing(all, folder, {rvui::Keep::What::Design, d.name, TextOf(d)}).empty() && all->designs.size() == 1 && all->designs[0] == d, "a design");
	{ std::ofstream out(folder / "strange.txt"); out << "face 1 2 x"; }
	p.name = "Zoë";
	{ std::ofstream out(folder / "copy.txt"); out << TextOf(p); }
	const auto again = ReadKept(folder);
	Must(again->faces.size() == 4 && again->designs.size() == 1 && again->designs[0] == d && again->faces[3].name == "Zoë" && again->faces[3].parts == p.parts, "read again after a restart, and strange files do no harm");
	Must(KeepThing(all, folder, {rvui::Keep::What::Face, "Anna", ""}).empty() && all->faces.size() == 3 && ReadKept(folder)->faces.size() == 3, "thrown away");
	Must(!KeepThing(all, folder / "copy.txt", {rvui::Keep::What::Face, "Zoë", TextOf(p)}).empty(), "a folder that cannot be made is told");
}

int main(int argc, char **argv)
{
	const std::string part = argc > 1 ? argv[1] : "";
	if (part == "read" || part.empty()) Read();
	if (part == "lists" || part.empty()) Lists();
	if (part == "choice" || part.empty()) Choice();
	if (part == "things" || part.empty()) Things();
	if (part == "speak" || part.empty()) Speak();
	std::printf(faults ? "%d faults\n" : "good\n", faults);
	return faults != 0;
}
