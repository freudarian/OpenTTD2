// Riverfold: tests of what can be found on the web. A folder takes the place of the web, and everything in it may be damaged or meant to do harm.
#include "look.h"
#include "rvui/finds.h"
#include "rvui/shelf.h"

namespace fs = std::filesystem;

namespace rvui {

static std::string TextIn(const fs::path &file) { std::ifstream in(file, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
static void Put(const fs::path &file, const std::string &text) { fs::create_directories(file.parent_path()); std::ofstream(file, std::ios::binary) << text; }
static std::vector<uint8_t> Raw(const std::string &s) { return {s.begin(), s.end()}; }

/** A web, and a computer beside it. */
struct Corner {
	fs::path root;
	FindList list;
	int calls = 0;
	explicit Corner(const char *part) : root(fs::temp_directory_path() / (std::string("rv-finds-") + part)) { fs::remove_all(root); fs::create_directories(root); }
	~Corner() { std::error_code no; fs::remove_all(root, no); }
	fs::path Web() const { return root / "web"; }
	FindPlaces Places() const { return {root / "addons", root / "saves", root / "files", root / "mp3", {root / "addons", root / "saved-addons"}, root / "got.txt"}; }
	Find &Offer(FindKind kind, const std::string &key, int32_t version, const std::string &name, const std::vector<std::pair<std::string, std::string>> &files)
	{
		Find f;
		f.kind = kind; f.key = key; f.version = version; f.name = name; f.maker = "Riverfold"; f.license = "CC0"; f.about = "About " + name + "."; f.day = 20270100 + version;
		for (const auto &[path, text] : files) { f.files.push_back({text.size(), secret::Sha256(reinterpret_cast<const uint8_t *>(text.data()), text.size()), path}); Put(Web() / f.Folder() / path, text); }
		list.all.push_back(f);
		Write();
		return list.all.back();
	}
	void Write() { Put(Web() / "finds.txt", TextOf(list)); }
	std::unique_ptr<Finds> Open(Fetch fetch = {})
	{
		if (!fetch) fetch = [this](const std::string &address, std::shared_ptr<Download> into) { calls++; FetchFile(address, *into); };
		auto f = std::make_unique<Finds>(Web().string(), Places(), std::move(fetch), int32_t(SAVE_VERSION));
		f->Look();
		Wait(*f);
		return f;
	}
	static void Wait(Finds &f) { for (int i = 0; i < 20000; i++) { f.Update(); if (!f.Busy()) { f.Update(); if (!f.Busy()) return; } std::this_thread::sleep_for(std::chrono::milliseconds(1)); } Check(false, "it never ends"); }
	static std::string Told(Finds &f) { std::string out; for (Finds::Message m; f.Take(m);) out += (m.good ? "+" : "-") + m.text + "\n"; return out; }
};
static std::vector<std::pair<std::string, std::string>> AddOnFiles(const fs::path &folder, const std::string &text = "")
{
	std::vector<std::pair<std::string, std::string>> out = {{"addon.txt", text.empty() ? TextIn(folder / "addon.txt") : text}};
	AddOn a; std::vector<AddOnProblem> no;
	ReadAddOn(out[0].second, a, no);
	for (const std::string &path : FilesOf(a)) out.push_back({path, TextIn(folder / path)});
	return out;
}
static const fs::path ALPS = fs::path(EXAMPLES) / "AddOns" / "alpine-valley", TOYS = fs::path(EXAMPLES) / "AddOns" / "toy-box";
static std::string Newer(std::string text, int version) { const size_t at = text.find("version 1"); return text.replace(at, 9, "version " + std::to_string(version)); }
static std::string Heights() { for (const auto &f : fs::directory_iterator(fs::path(DATA) / "heights")) if (f.path().extension() == ".png") return TextIn(f.path()); return ""; }
static std::string Game()
{
	MapChoices c;
	c.width = c.depth = 4;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	World w(g, Threads);
	SaveCard card;
	card.name = "The valley";
	const auto b = Pack(*w.Freeze(), card, 1, Threads);
	return {b.begin(), b.end()};
}
static Ask At(int tab = 0) { Ask a; a.window = Window::Finds; a.tab = tab; static const auto taste = std::make_shared<const Taste>(); a.taste = taste; return a; }
static Button ButtonOf(const Sheet &s, int32_t id) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return b; return {}; }
static const Row *RowWith(const Sheet &s, const std::string &name) { for (const Part &p : s.parts) if (p.kind == Part::Kind::Table) for (const Row &r : p.rows) if (r.cells[0].text == name) return &r; return nullptr; }

static void TestList()
{
	Corner at("list");
	Find &f = at.Offer(FindKind::AddOn, "alpine-valley", 1, "Alpine valley", AddOnFiles(ALPS));
	f.player = true; f.needs = {{"other", 3}}; f.game = 12; f.picture = Find::File{100, {}, "picture.png"};
	at.list.rules = "https://example.org/rules"; at.list.report = "https://example.org/report?x=1";
	FindList back;
	std::vector<std::string> no;
	Check(ReadFinds(TextOf(at.list), back, no) && no.empty() && TextOf(back) == TextOf(at.list) && back.all.size() == 1 && back.all[0].player && back.all[0].needs[0].version == 3, "the list comes back as it was");
	const std::string good = "\tname X\n\tfile 5 " + std::string(64, 'a') + " x.png\n", print = std::string(64, 'a');
	auto many = [&](const std::string &text) { no.clear(); return ReadFinds("finds 1\n" + text, back, no) ? int(back.all.size()) : -1; };
	Check(many("find land x 1\n" + good) == 1, "a good one");
	Check(many("find land x 1\r\n\tname X\r\n\tfile 5 " + print + " x.png\r\n\tlater something\r\nnews of later\r\n") == 1, "other ends of lines, and words of a later game");
	for (const std::string &bad : std::vector<std::string>{
		"find planet x 1\n" + good, "find land ../x 1\n" + good, "find land X 1\n" + good, "find land con 1\n\tname X\n\tfile 5 " + print + " con.png\n", "find land x 0\n" + good, "find land x -1\n" + good, "find land x\n" + good,
		std::string("find land x 1\n\tname X\n"), "find land x 1\n\tfile 5 " + print + " x.png\n", "find land x 1\n\tname X\n\tfile 0 " + print + " x.png\n", "find land x 1\n\tname X\n\tfile 99999999999 " + print + " x.png\n", "find land x 1\n\tname X\n\tfile 5 abc x.png\n",
		"find land x 1\n\tname X\n\tfile 5 " + print + " y.png\n", "find land x 1\n\tname X\n\tfile 5 " + print + " x.exe\n", "find land x 1\n\tname X\n\tfile 5 " + print + " a/x.png\n", "find land x 1\n" + good + "\tfile 5 " + print + " x.png\n",
		"find music x 1\n\tname X\n\tfile 5 " + print + " ../../a.mp3\n", "find music x 1\n\tname X\n\tfile 5 " + print + " /etc/a.mp3\n", "find music x 1\n\tname X\n\tfile 5 " + print + " C:/a.mp3\n", "find music x 1\n\tname X\n\tfile 5 " + print + " a\\b.mp3\n", "find music x 1\n\tname X\n\tfile 5 " + print + " aux.mp3\n", "find music x 1\n\tname X\n\tfile 5 " + print + " a.mp3\n\tfile 5 " + print + " A.mp3\n", "find music x 1\n\tname X\n\tfile 5 " + print + " .mp3\n",
		"find addon x 1\n\tname X\n\tfile 5 " + print + " a.png\n", "find land x 1\n\tname \xff\n" + good, "find land x 1\n\tpicture 400000 " + print + " p.png\n" + good})
		Check(many(bad) == 0 && no.size() == 1, "refused: " + bad.substr(0, 60));
	Check(many("find land x 1\n" + good + "find land x 1\n" + good + "find land y 1\n" + good + "find land x 2\n" + good) == 2, "twice, and one wrong one, without harm to the others");
	Check(many("rules http://example.org/\nreport https://example.org/ x\n") == 0 && back.rules.empty() && back.report.empty(), "only good pages");
	Check(!ReadFinds("", back, no) && !ReadFinds("<html>", back, no) && !ReadFinds("finds 2\n", back, no) && !ReadFinds(std::string(MOST_LIST + 1, '\n'), back, no), "what is no list");
}

static void TestGet()
{
	Corner at("get");
	at.Offer(FindKind::AddOn, "alpine-valley", 1, "Alpine valley", AddOnFiles(ALPS));
	at.Offer(FindKind::AddOn, "toy-box", 1, "Toy box", AddOnFiles(TOYS));
	const std::string small = "addon small-extra\nname Small extra\nmaker Ida\nversion 1\nlicense CC0\nneeds alpine-valley 1\nabout More.\n";
	at.Offer(FindKind::AddOn, "small-extra", 1, "Small extra", {{"addon.txt", small}}).needs = {{"alpine-valley", 1}};
	at.Offer(FindKind::Scenario, "the-valley", 1, "The valley", {{"the-valley.riverfold", Game()}});
	at.Offer(FindKind::Land, "hills", 1, "Hills", {{"hills.png", Heights()}});
	at.Offer(FindKind::Music, "tones", 1, "Tones", {{"low.mp3", TextIn(fs::path(DATA) / "tone-low.mp3")}, {"high.mp3", TextIn(fs::path(DATA) / "tone.mp3")}});
	at.Offer(FindKind::Script, "coal-baron", 1, "Coal baron", {{"coal-baron.txt", TextIn(fs::path(EXAMPLES) / "Scripted" / "coal-baron.txt")}});
	at.Offer(FindKind::Land, "later", 1, "Later", {{"later.png", Heights()}}).game = int32_t(SAVE_VERSION) + 1;
	at.Write();
	auto f = at.Open();
	const std::vector<Find> all = at.list.all;
	Check(at.calls == 1, "only the list was asked for", at.calls);
	Check(f->Get(all[2]).empty(), "an add-on that needs another one");
	at.Wait(*f);
	std::string told = at.Told(*f);
	Check(told.find("+Alpine valley") < told.find("+Small extra") && told.find('-') != 0, "both come, in this order: " + told);
	Check(f->Changed(FindKind::AddOn) && !f->Changed(FindKind::AddOn) && !f->Changed(FindKind::Land), "the game hears of it once");
	for (size_t i : {1, 3, 4, 5, 6}) Check(f->Get(all[i]).empty(), all[i].name);
	Check(!f->Get(all[7]).empty(), "not what only a later game can read");
	at.Wait(*f);
	told = at.Told(*f);
	Check(told.find("-") != 0 && told.find("\n-") == std::string::npos && std::count(told.begin(), told.end(), '\n') == 5, "all are here: " + told);
	std::vector<std::string> wrong;
	Shelf shelf = ReadShelf({{at.root / "addons"}, "", ""}, wrong);
	Check(shelf.addons.size() == 3 && wrong.empty() && shelf.languages.size() == 1, "the shelf reads the add-ons", double(shelf.addons.size()));
	std::string problem;
	std::vector<uint8_t> bytes;
	Check(ReadSave(at.root / "saves" / "Scenario the-valley.riverfold", bytes, problem) && Unpack(bytes, Threads, problem), "the scenario opens");
	Check(fs::exists(at.root / "files" / "hills.png") && fs::exists(at.root / "files" / "coal-baron.txt") && fs::exists(at.root / "mp3" / "tones" / "low.mp3"), "the others stand in their folders");
	for (const auto &e : fs::recursive_directory_iterator(at.root)) Check(e.path().extension() != ".part" && e.path().extension() != ".new", "no half file stays");

	/* After a new start everything is known. A new version takes the place of the old one. */
	const std::string two = Newer(TextIn(ALPS / "addon.txt"), 2);
	at.Offer(FindKind::AddOn, "alpine-valley", 2, "Alpine valley", AddOnFiles(ALPS, two));
	at.Offer(FindKind::Music, "tones", 2, "Tones", {{"high.mp3", TextIn(fs::path(DATA) / "tone-low.mp3")}});
	at.Offer(FindKind::Land, "hills", 2, "Hills", {{"hills.png", Heights() + "x"}});
	Put(at.root / "files" / "hills.png", "changed by the player");
	f = at.Open();
	Sheet s = f->Make(At());
	Check(RowWith(s, "Alpine valley")->cells[3].text == "New version" && RowWith(s, "Toy box")->cells[3].text == "Here" && RowWith(s, "Later")->cells[3].text.empty(), "what is new and what is here");
	Check(ButtonOf(s, 22).enabled && ButtonOf(s, 22).act.run().empty(), "update all");
	at.Wait(*f);
	told = at.Told(*f);
	Check(told.find("-Hills") != std::string::npos && TextIn(at.root / "files" / "hills.png") == "changed by the player", "what the player changed stays: " + told);
	Check(!fs::exists(at.root / "mp3" / "tones" / "low.mp3") && fs::exists(at.root / "mp3" / "tones" / "high.mp3"), "the song that is no longer in it has gone");
	wrong.clear();
	shelf = ReadShelf({{at.root / "addons"}, "", ""}, wrong);
	Check(shelf.addons.size() == 3 && std::count(shelf.addons.begin(), shelf.addons.end(), two) == 1, "one version of each", double(shelf.addons.size()));

	/* A saved game that uses the old version: exactly that one comes back, beside the new one. */
	f->Used({{TextIn(ALPS / "addon.txt"), {}}});
	at.Wait(*f);
	s = f->Make(At());
	Keep(s, "finds-lacks");
	Check(ButtonOf(s, 24).enabled && ButtonOf(s, 24).act.run().empty(), "this game lacks something");
	at.Wait(*f);
	told = at.Told(*f);
	Check(ButtonOf(f->Make(At()), 24).id == 0 && Lacking(at.root / "addons", {{TextIn(ALPS / "addon.txt"), {}}}).empty(), "and now it does not: " + told);
	Check(RowWith(f->Make(At()), "Alpine valley")->cells[3].text == "Here", "the new one is still the newest");

	/* Taking away. What did not come from here stays. */
	fs::create_directories(at.root / "saved-addons");
	fs::copy(ALPS, at.root / "saved-addons" / "mine", fs::copy_options::recursive);
	for (const Find &x : {all[0], all[1], all[2], all[3], all[5]}) Check(f->Drop(x).empty(), "take away " + x.name);
	Put(at.root / "mp3" / "tones" / "own.txt", "of the player");
	at.Wait(*f);
	told = at.Told(*f);
	Check(fs::is_empty(at.root / "addons") && fs::is_empty(at.root / "saves") && fs::exists(at.root / "mp3" / "tones" / "own.txt") && !fs::exists(at.root / "mp3" / "tones" / "high.mp3"), "all files are gone, and no others: " + told);
	Check(fs::exists(at.root / "saved-addons" / "mine" / "addon.txt") && !f->Drop(all[0]).empty(), "that of the player stays");
	s = f->Make(At());
	Check(RowWith(s, "Alpine valley") && !RowWith(s, "Alpine valley")->buttons[1].enabled, "and cannot be taken away here");
}

static void TestSafe()
{
	Corner at("safe");
	const auto alps = AddOnFiles(ALPS);
	/* What stands in the list is right, but the file is not what it must be. */
	auto refused = [&](FindKind kind, const std::string &key, const std::vector<std::pair<std::string, std::string>> &files, const std::string &what) {
		at.list.all.clear();
		fs::remove_all(at.root / "addons");
		const Find f = at.Offer(kind, key, 1, "X", files);
		auto finds = at.Open();
		const std::string no = finds->Get(f);
		at.Wait(*finds);
		const std::string told = at.Told(*finds);
		Check(no.empty() && told.rfind("-X: ", 0) == 0, what + ": " + told);
		size_t left = 0;
		for (const char *folder : {"addons", "saves", "files", "mp3"}) if (fs::exists(at.root / folder)) for (const auto &e : fs::recursive_directory_iterator(at.root / folder)) left += !e.is_directory();
		Check(left == 0, "nothing of it stays", double(left));
	};
	refused(FindKind::AddOn, "other", alps, "another add-on");
	auto more = alps; more.push_back({"run.bat", "format c:"});
	refused(FindKind::AddOn, "alpine-valley", more, "a file too many");
	refused(FindKind::AddOn, "alpine-valley", {alps[0]}, "a file too few");
	refused(FindKind::AddOn, "bad", {{"addon.txt", "addon bad\nname Bad\nversion 1\nfile picture x run.exe\n"}, {"run.exe", "MZ"}}, "a program");
	refused(FindKind::AddOn, "bad", {{"addon.txt", "addon bad\nname Bad\nversion 1\nfile sound whistle x.ogg\n"}, {"x.ogg", "MZ program"}}, "a program with the name of a sound");
	refused(FindKind::Land, "x", {{"x.png", "MZ program"}}, "no picture");
	refused(FindKind::Script, "x", {{"x.txt", "on start\n  delete(everything)\nend\n"}}, "no script");
	refused(FindKind::Scenario, "x", {{"x.riverfold", std::string(5000, 'x')}}, "no saved game");
	std::string game = Game();
	refused(FindKind::Scenario, "x", {{"x.riverfold", game.substr(0, game.size() / 2)}}, "half a saved game");
	game[game.size() / 2] = char(game[game.size() / 2] ^ 1);
	refused(FindKind::Scenario, "x", {{"x.riverfold", game}}, "one bit is different");
	refused(FindKind::Music, "x", {{"x.mp3", "ID3" + std::string(5000, 'x')}}, "no song");

	/* The web gives something else than the list says. */
	at.list.all.clear();
	const Find f = at.Offer(FindKind::AddOn, "alpine-valley", 1, "X", alps);
	for (const auto &[what, text] : std::vector<std::pair<std::string, std::string>>{{"shorter", "addon"}, {"longer", alps[0].second + "\n"}, {"changed", Newer(alps[0].second, 9)}}) {
		Put(at.Web() / f.Folder() / "addon.txt", text);
		auto finds = at.Open();
		finds->Get(f);
		at.Wait(*finds);
		const std::string told = at.Told(*finds);
		Check(told.rfind("-X: ", 0) == 0 && !fs::exists(at.root / "addons" / "alpine-valley"), what + ": " + told);
	}
	Put(at.Web() / f.Folder() / "addon.txt", alps[0].second);
	/* A file of the player, and a link to somewhere else. */
	const fs::path folder = at.root / "addons" / ("alpine-valley-" + secret::TextOf(f.files[0].print).substr(0, 8));
	fs::create_directories(at.root / "elsewhere");
	fs::create_directories(at.root / "addons");
	std::error_code no;
	fs::create_directory_symlink(at.root / "elsewhere", folder, no);
	if (!no) { // Windows lets not everybody make links.
		auto finds = at.Open();
		finds->Get(f);
		at.Wait(*finds);
		Check(fs::is_empty(at.root / "elsewhere"), "nothing is written behind a link: " + at.Told(*finds));
		fs::remove(folder);
	}
	at.list.all.clear();
	const Find land = at.Offer(FindKind::Land, "hills", 1, "Hills", {{"hills.png", Heights()}});
	Put(at.root / "files" / "hills.png", "of the player");
	{ auto finds = at.Open(); finds->Get(land); at.Wait(*finds); Check(at.Told(*finds)[0] == '-' && TextIn(at.root / "files" / "hills.png") == "of the player", "never over a file of the player"); }
	/* On the web every other sign in a path is written with %. */
	{
		FindList odd; odd.all.push_back(land); odd.all[0].kind = FindKind::Music; odd.all[0].key = "songs"; odd.all[0].files[0].path = "my song #1?.mp3";
		std::vector<std::string> asked;
		Finds web("https://example.org/r/", at.Places(), [&](const std::string &address, std::shared_ptr<Download> d) { asked.push_back(address); d->problem = "no"; d->over = true; }, 17);
		web.Look(); web.Get(odd.all[0]); web.Update();
		Check(asked.size() == 2 && asked[0] == "https://example.org/r/finds.txt" && asked[1] == "https://example.org/r/music/songs/1/my%20song%20%231%3F.mp3", asked.back());
		at.Wait(web);
	}
	/* No web, a page in the place of the list, and a stop. */
	{ auto finds = at.Open([](const std::string &, std::shared_ptr<Download> d) { d->problem = "There is no connection."; d->over = true; }); const Sheet s = finds->Make(At()); Check(Wrong(s, At()).empty() && s.parts[2].rows[0].cells[0].text.find("no connection") != std::string::npos, "no connection is told"); Keep(s, "finds-offline"); }
	Put(at.Web() / "finds.txt", "<html>Sign in to this hotel</html>");
	{ auto finds = at.Open(); Check(finds->Make(At()).parts[2].rows[0].cells[0].text.find("no list") != std::string::npos, "a page of a hotel is no list"); }
	at.Write();
	std::vector<std::shared_ptr<Download>> kept;
	{
		auto finds = at.Open([&](const std::string &address, std::shared_ptr<Download> d) { if (address.ends_with("finds.txt")) FetchFile(address, *d); else kept.push_back(d); });
		finds->Get(land); finds->Update();
		Check(kept.size() == 1 && kept[0]->most == land.files[0].size, "the limit goes along");
		kept[0]->have = land.files[0].size / 2; finds->Update();
		const Sheet s = finds->Make(At());
		Check(RowWith(s, "Hills")->cells[3].share > .4 && RowWith(s, "Hills")->buttons[0].act.run().empty() && kept[0]->stop && !finds->Busy(), "half of it, and then stopped");
		finds->Get(land); finds->Update();
	}
	Check(kept.size() == 2 && kept[1]->stop, "the end of the program stops what is under way");
	/* Needs in a circle end. */
	at.list.all.clear();
	at.Offer(FindKind::AddOn, "a", 1, "A", {{"addon.txt", "addon a\nname A\nversion 1\nneeds b 1\n"}}).needs = {{"b", 1}};
	at.Offer(FindKind::AddOn, "b", 1, "B", {{"addon.txt", "addon b\nname B\nversion 1\nneeds a 1\n"}}).needs = {{"a", 1}};
	at.Offer(FindKind::AddOn, "c", 1, "C", {{"addon.txt", "addon c\nname C\nversion 1\nneeds gone 1\n"}}).needs = {{"gone", 1}};
	at.Write();
	auto finds = at.Open();
	Check(finds->Get(at.list.all[0]).empty() && !finds->Get(at.list.all[2]).empty(), "what is needed is not there");
	at.Wait(*finds);
}

static void TestWindow()
{
	Corner at("window");
	const std::string heights = Heights();
	auto add = [&](FindKind kind, const std::string &key, const std::string &name, const std::string &maker, const std::string &about, uint64_t size, int version = 1) -> Find & {
		Find f;
		f.kind = kind; f.key = key; f.name = name; f.maker = maker; f.about = about; f.version = version; f.license = "CC BY 4.0"; f.day = 20261230 - int(at.list.all.size()); f.player = maker != "Riverfold";
		f.files.push_back({size, {}, kind == FindKind::AddOn ? "addon.txt" : kind == FindKind::Music ? "one.mp3" : key + (kind == FindKind::Scenario ? ".riverfold" : kind == FindKind::Land ? ".png" : ".txt")});
		at.list.all.push_back(f);
		return at.list.all.back();
	};
	at.Offer(FindKind::AddOn, "alpine-valley", 1, "Alpine valley", AddOnFiles(ALPS)).about = "Trains, cheese and covered bridges for the mountains.";
	at.Offer(FindKind::AddOn, "toy-box", 1, "Toy box", AddOnFiles(TOYS)).about = "A bus, a cottage, a tower, a station, a bridge and a track out of a toy box.";
	at.Write();
	{ auto f = at.Open(); f->Get(at.list.all[0]); f->Get(at.list.all[1]); at.Wait(*f); }
	at.Offer(FindKind::AddOn, "alpine-valley", 2, "Alpine valley", AddOnFiles(ALPS, Newer(TextIn(ALPS / "addon.txt"), 2))).about = "Trains, cheese and covered bridges for the mountains. Now with a cable railway.";
	add(FindKind::Scenario, "gold-in-the-hills", "Gold in the hills", "Riverfold", "Bring 2,000 bars of gold to the coast before 1925.", 9400000);
	add(FindKind::Land, "zeeland", "Zeeland", "Mirthe", "Islands and dikes, from open data about heights.", 2100000);
	add(FindKind::Music, "evening-trains", "Evening trains", "Otto K.", "Six calm songs with guitar and piano.", 31000000);
	add(FindKind::Script, "bus-queen", "The bus queen", "Amira", "A rival who only builds bus lines, and builds them well.", 14000);
	add(FindKind::AddOn, "narrow-gauge", "Narrow gauge", "Jonas", "Small trains for steep valleys.", 12000000).needs = {{"alpine-valley", 2}};
	add(FindKind::AddOn, "lighthouses", "Lighthouses of the north", "Mirthe", "Eleven lighthouses for every coast.", 5200000);
	add(FindKind::Scenario, "rebuild", "After the flood", "Jonas", "Half of the railways are gone. Connect all towns again.", 11800000);
	Find &cards = at.list.all[7];
	if (const char *picture = std::getenv("RV_PICTURE")) { const std::string p = TextIn(picture); cards.picture = Find::File{p.size(), secret::Sha256(reinterpret_cast<const uint8_t *>(p.data()), p.size()), "picture.png"}; Put(at.Web() / cards.Folder() / "picture.png", p); }
	else { cards.picture = Find::File{heights.size(), secret::Sha256(reinterpret_cast<const uint8_t *>(heights.data()), heights.size()), "picture.png"}; Put(at.Web() / cards.Folder() / "picture.png", heights); }
	at.list.report = "https://example.org/report"; at.list.rules = "https://example.org/rules";
	at.Write();
	std::vector<std::shared_ptr<Download>> slow;
	auto f = at.Open([&](const std::string &address, std::shared_ptr<Download> d) { if (address.find("evening") == std::string::npos) FetchFile(address, *d); else { d->have = 13400000; slow.push_back(d); } });
	auto look = [&](const Ask &ask, const std::string &name) { const Sheet s = f->Make(ask); Show(s); Keep(s, name); const std::string bad = Wrong(s, ask); Check(!s.gone && bad.empty(), name + " " + bad); return s; };
	Sheet s = look(At(), "finds");
	const Row *valley = RowWith(s, "Alpine valley"), *zeeland = RowWith(s, "Zeeland");
	Check(valley && zeeland && s.parts.size() == 3, "one row for each, and nothing chosen");
	if (!valley || !zeeland) return;
	f->Get(at.list.all[5]); f->Update();
	s = look(At(), "finds-coming");
	Ask one = *RowWith(s, "Narrow gauge")->act->go;
	f->Make(one); f->Update(); f->Update();
	s = look(one, "finds-one");
	Check(s.title == "Narrow gauge" && s.parts.size() == 3 && ButtonOf(s, 30).enabled && ButtonOf(s, 32).act.web == at.list.report && s.back && s.back->picked.empty(), "one by itself, and the way back");
	Check(cards.picture && s.parts[0].rows[0].cells[0].picture && f->PictureOf(s.parts[0].rows[0].cells[0].key), "with its picture");
	s = look(At(2), "finds-scenarios");
	Check(s.parts[2].total == 2, "only scenarios");
	s = look(At().With(0, 1), "finds-here");
	Check(s.parts[2].total == 3, "only what is here or on its way", s.parts[2].total);
	Ask find = At(); find.find = "mirthe";
	Check(f->Make(find).parts[2].total == 2, "by its maker");
	for (const int sort : {1, 2, 3}) { Ask a = At(); a.sort = sort; a.down = sort == 3; s = f->Make(a); Check(Wrong(s, a).empty() && s.parts[2].rows[0].cells[0].text == (sort == 1 ? "After the flood" : sort == 2 ? "The bus queen" : "Evening trains"), "sorted " + s.parts[2].rows[0].cells[0].text, sort); }
	const uint64_t stamp = f->Make(At()).stamp;
	const uint32_t turn = f->Turn();
	slow[0]->have = 26000000; f->Update();
	Check(f->Turn() != turn && f->Make(At()).stamp != stamp, "the bar moves");
	f->Stop(at.list.all[5].Id());
	/* Without a place on the web. */
	Finds none("", at.Places(), {}, 17);
	none.Look(); at.Wait(none);
	s = none.Make(At());
	Show(s); Keep(s, "finds-no-list");
	Check(Wrong(s, At()).empty() && !ButtonOf(s, 23).enabled && RowWith(s, "Toy box"), "without a list only what is here");
}

/** Damaged lists and files: everything is refused or right, and nothing breaks. */
static void TestWild()
{
	Corner at("wild");
	at.Offer(FindKind::AddOn, "alpine-valley", 1, "Alpine valley", AddOnFiles(ALPS)).needs = {{"x", 1}};
	at.Offer(FindKind::Land, "hills", 1, "Hills", {{"hills.png", Heights()}});
	at.Offer(FindKind::Script, "coal-baron", 1, "Coal baron", {{"coal-baron.txt", TextIn(fs::path(EXAMPLES) / "Scripted" / "coal-baron.txt")}});
	const std::string good = TextOf(at.list);
	const char *wild = std::getenv("RV_WILD");
	const int times = wild ? std::atoi(wild) : 20000;
	Random r{7};
	int read = 0;
	for (int i = 0; i < times; i++) {
		std::string t = good;
		for (int k = 0; k < 1 + int(r.Next() % 4); k++) {
			const size_t a = r.Next() % t.size(), n = std::min<size_t>(r.Next() % 40, t.size() - a);
			switch (r.Next() % 4) { case 0: t[a] = char(r.Next()); break; case 1: t.erase(a, n); break; case 2: t.insert(a, t.substr(r.Next() % t.size(), n)); break; default: t.insert(a, r.Next() % 2 ? "\n" : "\t"); }
			if (t.empty()) t = "x";
		}
		FindList out;
		std::vector<std::string> no;
		if (!ReadFinds(t, out, no)) continue;
		read++;
		FindList again;
		const bool same = ReadFinds(TextOf(out), again, no) && TextOf(again) == TextOf(out);
		if (!same) { Check(false, "what was read can be written and read again: " + t); break; }
		for (const Find &f : out.all) for (const Find::File &file : f.files) if (file.path.find("..") != std::string::npos || file.path[0] == '/' || file.path.find(':') != std::string::npos) Check(false, "a path that leads away: " + file.path);
	}
	Check(read > times / 4, "many of them still are a list", read);
	/* The right checksum of a damaged file: only its content can say that it is wrong. */
	for (int i = 0; i < times / 40; i++) {
		Find f = at.list.all[size_t(i) % at.list.all.size()];
		std::vector<std::vector<uint8_t>> bytes;
		for (Find::File &file : f.files) {
			std::vector<uint8_t> b = Raw(TextIn(at.Web() / f.Folder() / file.path));
			if (r.Next() % 2) b[r.Next() % b.size()] = uint8_t(r.Next());
			if (r.Next() % 4 == 0) b.resize(1 + r.Next() % b.size());
			file.size = b.size(); file.print = secret::Sha256(b.data(), b.size());
			bytes.push_back(std::move(b));
		}
		WhyNotFind(f, bytes);
	}
	Check(true, "nothing broke");
}

} // namespace rvui

int main(int count, char **words)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	const std::string part = count > 1 ? words[1] : "";
	using namespace rvui;
	if (part.empty() || part == "list") TestList();
	if (part.empty() || part == "get") TestGet();
	if (part.empty() || part == "safe") TestSafe();
	if (part.empty() || part == "window") TestWindow();
	if (part.empty() || part == "wild") TestWild();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
