// Riverfold: whole evenings: the menu, continue, saving, loading, open to others, a guest who leaves, and back to the menu.
#include "look.h"
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include "rvui/lessons.h"
#include "rvui/likes.h"
#include "rv/tales.h"
#include "rvui/loop.h"

namespace rvui {

namespace fs = std::filesystem;
static fs::path Folder(const char *name) { const char *t = std::getenv("RV_EVENING"); return (t ? fs::path(t) : fs::temp_directory_path()) / ("riverfold-evening-" + std::string(name)); }
static fs::path Empty(const char *name) { std::error_code e; fs::remove_all(Folder(name), e); return Folder(name); }

/** What a game does with a GameLoop, without pictures. */
struct Seat {
	GameLoop g;
	std::vector<std::string> told;
	std::vector<Window> opened;
	double longest = 0;
	explicit Seat(const fs::path &folder, const fs::path &shelf = {}) : g({"evening 1", folder, shelf, Threads, [] { return std::vector<uint8_t>{1, 2, 3}; }}) {}
	void Frame(double seconds = 0.05)
	{
		const double at = Now();
		this->g.Update(seconds);
		this->longest = std::max(this->longest, Now() - at);
		if (rv::World *w = this->g.Now()) w->changed.clear();
		if (rv::World *w = this->g.Seen()) w->changed.clear();
		GameLoop::Message m;
		while (this->g.Take(m)) this->told.push_back(m.text);
		Ask a;
		while (this->g.Take(a)) { this->opened.push_back(a.window); const std::string bad = Wrong(this->g.together.Make(a), a); if (!bad.empty()) Check(false, "a window: " + bad); }
	}
	bool Heard(const std::string &part) const { for (const std::string &t : this->told) if (t.find(part) != std::string::npos) return true; return false; }
	std::string All() const { std::string out; for (const std::string &t : this->told) out += " | " + t; return out; }
	uint64_t Print() const { return this->g.Now() ? this->g.Now()->Digest() : 0; }
	std::string Press(const std::string &text, const std::string &with = "")
	{
		Ask a; a.window = Window::Play; a.company = this->g.together.Company(); a.player = this->g.together.Player();
		const Sheet s = this->g.together.Make(a);
		for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.text == text || b.tip == text) {
			Given given; given.text = with; given.number = std::atoll(with.c_str());
			const Act act = b.Do(given);
			return !b.enabled ? b.why : act.run ? act.run() : "nothing happens";
		}
		return "no button " + text;
	}
};
static bool Until(const std::vector<Seat *> &seats, const std::function<bool()> &good, double seconds = 40, double frame = 0.004)
{
	for (const double end = Now() + seconds * 1000; Now() < end;) { for (Seat *s : seats) s->Frame(frame); if (good()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
	return good();
}
static bool Idle(Seat &s) { return Until({&s}, [&] { return s.g.Now() && s.g.Is().busy == GameLoop::Busy::No && !s.g.Is().saving; }, 40, 0); } ///< Without time in the world.
static void Play(Seat &s, int steps) { for (int i = 0; i < steps; i++) s.Frame(World::STEP); }
static NewWorld Small(uint32_t seed)
{
	NewWorld n;
	n.map.seed = seed; n.map.width = n.map.depth = 4; n.map.first_year = 1950;
	n.settings[Setting::Rivals] = 0;
	return n;
}
static Command Rename(Seat &s, const std::string &name) { NameCompany r; r.name = name; return {s.g.together.Company(), EconomyCommand{r}, s.g.together.Player()}; }

/** Alone, for three evenings. */
static void TestAlone()
{
	const fs::path folder = Empty("alone");
	uint64_t print = 0;
	std::string newest;
	{
		Seat s(folder);
		Check(s.g.InMenu() && !s.g.Now(), "the program starts in the menu");
		s.g.Start();
		Check(s.g.Is().busy == GameLoop::Busy::Loading && s.g.Is().covers, "something loads");
		Check(Idle(s) && s.g.InMenu() && s.g.From().empty(), "the first game lies behind the menu");
		const uint64_t tick = s.g.Now()->tick;
		Play(s, 40);
		Check(s.g.Still() && s.g.Now()->tick == tick, "and stands still");
		GameLoop::Menu m = s.g.Offers();
		Check(m.can_continue && m.at_once && !m.can_go_back && !m.guest, "the menu offers it");

		/* A new game. */
		s.g.New(Small(5));
		Check(s.g.Is().busy == GameLoop::Busy::Making && s.g.Is().covers, "a world is made: " + s.g.Is().text);
		const uint32_t number = s.g.Number();
		Check(Idle(s) && !s.g.InMenu() && s.g.Number() != number && s.g.Now()->Map()->Choices().seed == 5 && s.g.Now()->Money()->Today().year == 1950, "a new world, without the menu");
		Check(s.g.Saves().empty(), "the first game was not saved, because nobody played in it");
		Check(s.g.Do(Rename(s, "Evening Lines")).result.ok, "a name for the company");
		Play(s, 200);
		Check(s.g.Now()->tick >= 199, "time runs", double(s.g.Now()->tick));

		/* Saving, and the menu. */
		s.g.Save("My : first/save?");
		print = s.Print();
		s.g.ToMenu();
		m = s.g.Offers();
		Check(m.at_once && m.can_go_back && m.can_save, "saved, so there is nothing to load even while it is written");
		Check(Idle(s) && s.Heard("is saved") && s.g.Saves().size() == 1 && s.g.Saves()[0].card.name == "My : first/save?" && s.g.Saves()[0].card.company == "Evening Lines" && s.g.Saves()[0].card.picture.size() == 3, "it stands in the list: " + (s.g.Saves().empty() ? "" : s.g.Saves()[0].file));
		const uint32_t same = s.g.Number();
		s.g.Continue();
		Check(!s.g.InMenu() && s.g.Number() == same && s.g.Is().busy == GameLoop::Busy::No && s.Print() == print, "continue goes straight in, without loading");
		Play(s, 100);
		s.g.Escape();
		Check(s.g.InMenu() && !s.g.Offers().at_once, "after playing on it is another one");
		const uint64_t later = s.Print();
		s.g.Escape();
		Check(!s.g.InMenu() && s.Print() == later, "escape goes back into the game");

		/* Quick save, and back to it. */
		s.g.QuickLoad();
		Play(s, 1);
		Check(s.Heard("no quick save"), "there is no quick save yet");
		s.g.QuickSave();
		const uint64_t quick = s.Print();
		Play(s, 60);
		s.g.QuickSave(); // Twice, while the first one is still being written.
		const uint64_t second = s.Print();
		Play(s, 60);
		Check(s.Print() != quick, "it goes on");
		s.g.QuickLoad();
		const uint64_t left = s.g.Now()->tick;
		const bool idle = Idle(s);
		Check(idle && s.Print() == second && !s.g.InMenu(), "back to the last quick save, steps back", double(left - s.g.Now()->tick));
		Check(s.g.Saves().size() == 3 && s.g.Saves()[0].card.name.starts_with("Autosave"), "what was left behind is saved too", double(s.g.Saves().size()));

		/* Ten minutes later it saves by itself. */
		s.g.Do(Rename(s, "Evening Lines Again"));
		for (int i = 0; i < 1300 && !s.Heard("nothing"); i++) s.Frame(0.5);
		Idle(s);
		int autosaves = 0;
		for (const SavedGame &x : s.g.Saves()) autosaves += x.card.name.starts_with("Autosave");
		Check(autosaves >= 2, "it saves by itself", autosaves);

		/* One file goes while another one is written: the list must not bring it back. */
		const auto file_of = [&](const char *name) { std::string out; for (const SavedGame &x : s.g.Saves()) if (x.card.name == name) out = x.file; return out; };
		const size_t many = s.g.Saves().size();
		s.g.Save("Goes away");
		Idle(s);
		s.g.Save("One more");
		Check(!file_of("Goes away").empty(), "it was there");
		s.g.Remove(file_of("Goes away"));
		Idle(s);
		Check(s.g.Saves().size() == many + 1 && file_of("Goes away").empty() && s.g.Saves()[0].card.name == "One more", "a game that goes while another is saved stays away", double(s.g.Saves().size()));
		s.g.Remove(file_of("One more"));
		Play(s, 20);
		Check(s.g.Saves().size() == many, "and that one can go too", double(s.g.Saves().size()));

		s.g.Quit();
		print = s.Print();
		Check(Until({&s}, [&] { return s.g.MayClose(); }) && s.Print() == print, "saves, and then the program can close");
		std::printf("     longest frame %.0f ms;%s\n", s.longest, s.All().c_str());
	}
	{
		/* The next evening. The player clicks before the world is there. */
		Seat s(folder);
		Check(!s.g.Saves().empty() && s.g.Saves()[0].card.name == "Last game", "the last game is the newest");
		s.g.Start();
		const uint32_t number = s.g.Number();
		s.g.Continue();
		Check(Idle(s) && !s.g.InMenu() && s.Print() == print && s.g.Number() == number + 1, "continue: the same world, loaded once");
		Play(s, 50);
		/* A name that is taken in other letters, and one of nothing. */
		s.g.Save("my first save"); s.g.Save("..."); s.g.Save("CON");
		Check(Idle(s) && s.Heard("name with letters"), "strange names");
		std::set<std::string> files;
		for (const SavedGame &x : s.g.Saves()) files.insert(x.file);
		Check(files.contains("my first save 2") && files.contains("Game CON"), "each game has its own file");
		/* The overseer found these: a game of the player was written over. */
		const size_t many = s.g.Saves().size();
		s.told.clear();
		s.g.Save("CON"); Idle(s);
		Check(s.Heard("with this name already") && s.g.Saves().size() == many, "a name that is there is refused");
		s.g.Rename("Game CON", "MY : first/SAVE?");
		Check(s.g.Saves().size() == many && s.g.Is().busy == GameLoop::Busy::No, "also for another name");
		for (const char *own : {"quick", "Last Game", "autosave-1", "Autosave-2"}) { s.g.Save(own); Idle(s); }
		s.g.Save(); s.g.Save(); Idle(s);
		std::set<std::string> after;
		for (const SavedGame &x : s.g.Saves()) after.insert(x.file);
		Check(after.contains("Game quick") && !after.contains("Game Last Game") && after.contains("Game autosave-1") && after.contains("Game Autosave-2") && s.g.Saves().size() == many + 5, "names that the game uses itself get another file:" + [&] { std::string all; for (const std::string &f : after) all += " " + f + ";"; return all; }());
		s.g.Save("Z\xc3\xbcrich"); s.g.Save("Z\xc3\x9cRICH"); Idle(s);
		after.clear();
		for (const SavedGame &x : s.g.Saves()) after.insert(x.file);
		Check(after.contains("Z\xc3\xbcrich") && after.contains("Z\xc3\x9cRICH 2"), "names that are one file on some computers");
		std::ofstream(folder / "odd \xff name.riverfold", std::ios::binary) << "x";
		fs::create_directory(folder / "folder.riverfold");
		s.g.Load("folder");
		s.g.Remove("Game CON");
		s.g.Load("Game CON");
		s.Frame();
		Check(s.Heard("gone") && s.g.Now(), "a deleted one is gone");
		/* Making a world and thinking again. */
		const uint64_t here = s.Print();
		s.g.New(Small(9));
		for (int i = 0; i < 5; i++) s.Frame();
		s.g.Cancel();
		Check(Idle(s) && s.Print() == here && !s.g.InMenu(), "cancelled, and nothing has changed");
		NewWorld wrong = Small(9);
		wrong.map.width = 7;
		s.g.New(wrong);
		Check(Idle(s) && s.g.Now()->Map()->Choices().seed != 9, "a world that is not possible:" + s.All());
		s.g.Back();
		Play(s, 30);
		s.g.Quit();
		Until({&s}, [&] { return s.g.MayClose(); });
	}
	{
		/* The newest file is damaged. */
		std::string file;
		{ Seat s(folder); file = s.g.Saves()[0].file; }
		const fs::path path = folder / (file + ".riverfold");
		fs::resize_file(path, fs::file_size(path) / 2);
		Seat s(folder);
		s.g.Start();
		Check(Idle(s) && s.g.InMenu() && s.Heard("older one"), "a damaged save: the one before it comes instead:" + s.All());
		std::error_code e;
		fs::remove(OlderSave(path), e);
		Seat t(folder);
		t.g.Start();
		Check(Idle(t) && t.g.From() != file && !t.g.From().empty(), "or the next one: " + t.g.From());
	}
	{
		/* Saving fails, because the folder is a file now. */
		const fs::path bad = Empty("bad");
		Seat s(bad);
		s.g.New(Small(3));
		Idle(s);
		Play(s, 20);
		std::error_code e;
		fs::remove_all(bad, e);
		std::ofstream(bad) << "x";
		s.g.Quit();
		Until({&s}, [&] { return !s.g.Is().saving; }, 10);
		Check(!s.g.MayClose() && s.Heard("Quit again") && s.g.Touched(), "the program does not close when saving fails:" + s.All());
		s.g.Quit();
		Check(Until({&s}, [&] { return s.g.MayClose(); }, 5), "the second time it does");
		fs::remove(bad, e);
	}
}

/** Two players. */
static void TestTogether()
{
	Seat a(Empty("anna")), b(Empty("bob"));
	a.g.New(Small(5)); b.g.New(Small(6));
	Check(Idle(a) && Idle(b), "two games");
	Play(a, 100); Play(b, 60);
	const uint64_t bobs = b.g.Now()->Map()->Digest();
	Check(a.Press("Only to change when another program uses this number", "28485").empty() && a.Press("Only who knows the password can come in. Empty: none", "sesame").empty(), "a port and a password");
	a.g.Host();
	a.Frame();
	Check(a.g.together.Is() == Together::Role::Open && a.opened.size() == 1 && a.opened[0] == Window::Players, "open to others" + a.All());
	const uint64_t tick = a.g.Now()->tick;
	a.g.ToMenu();
	Play(a, 20);
	Check(!a.g.Still() && a.g.Now()->tick > tick, "with others the game goes on behind the menu");
	a.g.Back();

	b.g.ToMenu();
	b.g.Join("nonsense::");
	Check(Until({&a, &b}, [&] { return b.Heard("no address either"); }, 5) && b.g.Now(), "a wrong address" + b.All());
	b.g.Join("127.0.0.1:28485");
	Check(b.g.Is().busy == GameLoop::Busy::Joining, "joining: " + b.g.Is().text);
	Check(Until({&a, &b}, [&] { return !b.opened.empty(); }) && b.opened[0] == Window::Play && b.opened.size() == 1, "the window for the password opens");
	Check(b.g.InMenu() && b.g.Now() && b.g.Now()->Map()->Digest() == bobs, "the own world is still there");
	const std::string no = b.Press("Give the password of this game", "sesame");
	Check(no.empty() && Until({&a, &b}, [&] { return b.g.together.Is() == Together::Role::Guest; }), "in " + no + b.All());
	Check(!b.g.InMenu() && b.g.Now()->Map()->Choices().seed == 5 && b.g.Offers().guest && !b.g.Offers().can_save, "bob sees the world of anna");
	Check(Until({&a, &b}, [&] { return !b.g.Is().saving; }) && b.g.Saves().size() == 1, "and his own is saved", double(b.g.Saves().size()));
	b.g.Save("mine?");
	b.Frame();
	Check(b.Heard("belongs to somebody else"), "a guest can't save it");
	b.g.ToMenu();
	Check(!b.g.Still(), "no guest can stop time with the menu");
	const uint64_t then = b.g.Now()->tick;
	Until({&a, &b}, [&] { return b.g.Now()->tick > then + 20; });
	Check(b.g.Now()->tick > then + 20, "it goes on");

	/* Bob leaves. */
	b.g.Leave();
	Check(Until({&a, &b}, [&] { return b.g.Now() && b.g.Is().busy == GameLoop::Busy::No; }) && b.g.InMenu() && b.g.Now()->Map()->Digest() == bobs && b.g.Now()->tick >= 59, "bob leaves: the menu, with his own game behind it" + b.All());
	Check(b.g.Offers().at_once, "he can go on at once");
	b.g.Continue();
	Play(b, 30);
	Check(!b.g.InMenu() && b.g.together.Is() == Together::Role::Alone, "and does");
	a.g.Do(Rename(a, "Still Here"));
	Check(a.g.together.Is() == Together::Role::Open && a.g.Now()->tick > tick, "anna plays on");

	/* He comes back with his ticket, and anna closes her game. */
	b.opened.clear();
	b.g.Join("127.0.0.1:28485");
	Check(Until({&a, &b}, [&] { return b.g.together.Is() == Together::Role::Guest || !b.opened.empty(); }), "bob comes back");
	if (b.g.together.Is() != Together::Role::Guest) { b.Press("Give the password of this game", "sesame"); Until({&a, &b}, [&] { return b.g.together.Is() == Together::Role::Guest; }); }
	b.opened.clear();
	a.g.Quit();
	Check(Until({&a, &b}, [&] { return a.g.MayClose(); }), "anna quits");
	Check(Until({&a, &b}, [&] { return !b.opened.empty(); }) && b.opened[0] == Window::Play && b.g.Now(), "bob sees the last world, and a window with the ways on" + b.All());
	const std::string alone = b.Press("Go on alone");
	Check(alone.empty() && b.g.together.Is() == Together::Role::Alone, "he goes on alone with it: " + alone);
	Play(b, 40);
	Check(b.g.Touched() && b.g.From().empty(), "that is a new game of his own");
	b.g.Save("From Anna");
	const uint64_t print = b.Print();
	const uint8_t company = b.g.together.Company();
	b.g.ToMenu();
	b.g.Load(b.g.Saves()[0].file);
	Idle(b);
	b.g.Load("From Anna");
	Check(Idle(b) && b.Print() == print && b.g.together.Company() == company, "saved with the right company", company);
	b.g.Quit();
	Until({&b}, [&] { return b.g.MayClose(); });

	/* Nobody at home there. */
	Seat c(Empty("carl"));
	c.g.Start();
	Idle(c);
	const uint64_t mine = c.Print();
	c.g.Join("127.0.0.1:28499");
	Check(Until({&c}, [&] { return c.g.together.Is() == Together::Role::Alone; }) && c.g.InMenu() && c.Print() == mine && !c.told.empty(), "nobody is there, and the own world stays:" + c.All());
}

/** Games with other add-ons, one after the other. */
static void TestAddOns()
{
	const fs::path folder = Empty("addons");
	std::ifstream in(std::string(EXAMPLES) + "/AddOns/alpine-valley/addon.txt", std::ios::binary);
	std::stringstream text;
	text << in.rdbuf();
	NewWorld with = Small(7);
	with.addons.push_back({text.str(), {}});
	Seat s(folder);
	s.g.New(Small(5));
	Idle(s);
	Play(s, 40);
	const uint64_t plain = s.Print();
	s.g.New(with);
	Check(Idle(s) && Goods().used.size() == 1 && s.g.Now()->Map()->Choices().seed == 7 && !s.g.InMenu(), "a new game with an add-on, after one without:" + s.All());
	Check(s.g.Saves().size() == 1, "the other one is saved", double(s.g.Saves().size()));
	Play(s, 40);
	const uint64_t alps = s.Print();
	const std::string first = s.g.Saves()[0].file;
	s.g.Load(first);
	Check(Idle(s) && Goods().used.empty() && s.Print() == plain, "back to the one without");
	const std::string second = s.g.Saves()[0].file;
	NewWorld broken = Small(8);
	broken.addons.push_back({"this is no add-on", {}});
	Play(s, 20);
	const uint64_t now = s.Print();
	s.g.New(broken);
	Check(Idle(s) && s.Print() == now && s.g.InMenu(), "add-ons that don't work: the own game is still there:" + s.All());
	s.g.Load(second);
	Check(Idle(s) && Goods().used.size() == 1 && s.Print() == alps && !s.g.InMenu(), "and to the one with it");
	s.g.Quit();
	Until({&s}, [&] { return s.g.MayClose(); });
}

static const Button *Find(const Sheet &s, const std::string &text) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.text == text) return &b; return nullptr; }
/** Presses a button, as the game does. */
static std::string Click(Seat &s, Ask &ask, const std::string &text, const Given &given = {})
{
	const Sheet sheet = s.g.Make(ask);
	const Button *b = Find(sheet, text);
	if (!b) return "no button " + text;
	if (!b->enabled) return b->why;
	const Act act = b->Do(given);
	const std::string no = act.run ? act.run() : "";
	if (no.empty() && act.go) ask = *act.go;
	if (act.taste) { ask.taste = std::make_shared<const Taste>(*act.taste); s.g.Likes(*act.taste); }
	return no;
}
static const Part &Table(const Sheet &s) { for (const Part &p : s.parts) if (p.kind == Part::Kind::Table) return p; return s.parts.at(0); }

/** The window for saved games. */
static void TestSaves()
{
	const fs::path folder = Empty("window");
	Seat s(folder);
	Ask ask;
	ask.window = Window::Saves;
	Check(Wrong(s.g.Make(ask), ask).empty() && !Find(s.g.Make(ask), "Save this game"), "without a world " + Wrong(s.g.Make(ask), ask));
	s.g.New(Small(3));
	Idle(s);
	ask.taste = std::make_shared<const Taste>();
	s.g.Do(Rename(s, "Evening Lines"));
	std::vector<uint64_t> prints;
	Given g;
	for (const char *name : {"First", "Second one", "Third"}) {
		Play(s, 30);
		g.text = name;
		const std::string no = Click(s, ask, "Save this game", g);
		prints.push_back(s.Print());
		Idle(s);
		if (!no.empty()) Check(false, no);
	}
	Check(!Click(s, ask, "Save this game", g).empty(), "the same name is not saved over by accident");
	Sheet sheet = s.g.Make(ask);
	Check(Wrong(sheet, ask).empty() && Table(sheet).rows.size() == 3 && Table(sheet).total == 3 && Table(sheet).rows[0].cells[1].text == "Evening Lines", "three games " + Wrong(sheet, ask), double(Table(sheet).rows.size()));
	ask.sort = 1;
	Check(Table(s.g.Make(ask)).rows[1].cells[0].text == "Second one", "sorted by name");
	ask.find = "SECOND";
	sheet = s.g.Make(ask);
	Check(Table(sheet).rows.size() == 1, "searching");
	ask = *Table(sheet).rows[0].act->go;
	ask.find.clear();
	sheet = s.g.Make(ask);
	Check(Wrong(sheet, ask).empty() && Find(sheet, "Delete") && Find(sheet, "Load") && sheet.parts.size() == 6 && s.g.PictureOf(ask.picked.at(0)), "its details " + Wrong(sheet, ask), double(sheet.parts.size()));

	/* Another name: the same game, as old as it was, and the file goes along. */
	const std::string newest = s.g.Saves()[0].file;
	g.text = "Zweite: Fahrt";
	Check(Click(s, ask, "Another name", g).empty() && s.g.Saves().size() == 3 && s.g.Saves()[0].file == newest, "another name:" + s.All());
	bool there = false;
	for (const SavedGame &x : s.g.Saves()) there |= x.card.name == g.text && x.problem.empty() && x.card.company == "Evening Lines";
	Check(there && !fs::exists(folder / "Second one.riverfold") && !fs::exists(folder / "Second one.players"), "nothing of the old name is left");
	ask.find = "fahrt";
	ask = *Table(s.g.Make(ask)).rows[0].act->go;
	Check(Click(s, ask, "Load").empty() && Idle(s) && s.Print() == prints[1], "and it loads");
	const std::string from = s.g.From();
	Play(s, 20);
	Check(Click(s, ask, "Save over it").empty(), "saving over it");
	const uint64_t now = s.Print();
	Play(s, 20);
	Idle(s);
	Check(Click(s, ask, "Load").empty() && Idle(s) && s.Print() == now && s.g.From() == from, "gives the newer one");
	const size_t before = s.g.Saves().size();
	Check(Click(s, ask, "Delete").empty() && s.g.Saves().size() == before - 1, "deleted", double(before));

	/* How often by itself, and how many are kept. */
	g.number = 2;
	Check(Click(s, ask, "Every 10 minutes", g).empty() && s.g.together.save_every == 2, "every two minutes");
	g.number = 2;
	Click(s, ask, "Keep 3", g);
	for (int i = 0; i < 4; i++) { s.g.Do(Rename(s, "Line " + std::to_string(i))); for (int k = 0; k < 130; k++) s.Frame(1); Idle(s); }
	int slots = 0;
	for (const SavedGame &x : s.g.Saves()) slots += x.file.starts_with("autosave-") && x.card.company.starts_with("Line ");
	Check(slots == 2, "the last two are kept", slots);
	g.number = 0;
	Check(Click(s, ask, "Every 2 minutes", g).empty(), "and never");
	const int64_t last = s.g.Saves()[0].written;
	s.g.Do(Rename(s, "Quiet Lines"));
	for (int k = 0; k < 200; k++) s.Frame(1);
	Idle(s);
	Check(s.g.Saves()[0].written == last, "then it does not");
	Taste read;
	ReadLikes(read, TextOfLikes(*ask.taste));
	Check(read.save_every == 0 && read.save_slots == 2, "the choice is kept");

	/* A file that is no game. */
	std::ofstream(folder / "Broken.riverfold", std::ios::binary) << "nonsense";
	Seat t(folder);
	t.g.Start();
	Idle(t);
	Ask look;
	look.window = Window::Saves; look.sort = 1; look.find = "broken";
	sheet = t.g.Make(look);
	Check(Table(sheet).rows.size() == 1, "a damaged file is in the list");
	look = *Table(sheet).rows[0].act->go;
	sheet = t.g.Make(look);
	Check(Wrong(sheet, look).empty() && !Find(sheet, "Load")->enabled && Click(t, look, "Delete").empty() && !fs::exists(folder / "Broken.riverfold"), "it can only be deleted " + Wrong(sheet, look));

	/* A scenario that came from the web, newer than all others: it is in the list, and the menu goes on with the game of the player until somebody saves in it. */
	const std::string mine = t.g.Offers().newest;
	fs::copy_file(folder / (t.g.Saves()[0].file + GameLoop::END), folder / "Scenario hills.riverfold");
	fs::last_write_time(folder / "Scenario hills.riverfold", fs::file_time_type::clock::now() + std::chrono::hours(1));
	t.g.Read();
	Check(t.g.Saves()[0].file == "Scenario hills" && t.g.Offers().newest == mine && !mine.empty(), "the menu goes on with the player's own game");
	t.g.Load("Scenario hills");
	Idle(t);
	Check(t.g.From() == "Scenario hills", "the scenario opens");
	t.g.Over("Scenario hills");
	Idle(t);
	Check(!t.g.Saves()[0].world.empty() && t.g.Saves()[0].file == "Scenario hills", "saved in it, it is the player's");
}

/** Somebody who clicks on everything, in any order. */
static void TestWild(uint32_t seed)
{
	Seat s(Empty(("wild" + std::to_string(seed)).c_str()));
	Random r{seed};
	s.g.Start();
	int worlds = 0;
	uint32_t number = 0;
	for (int i = 0; i < 90; i++) {
		const double at = Now();
		const uint32_t what = r.Below(16);
		switch (what) {
			case 0: s.g.Continue(); break;
			case 1: s.g.ToMenu(); break;
			case 2: s.g.Back(); break;
			case 3: if (r.Below(3) == 0) s.g.New(Small(1 + r.Below(3))); break;
			case 4: s.g.Save(r.Below(2) ? "One" : "Two"); break;
			case 5: s.g.QuickSave(); break;
			case 6: s.g.QuickLoad(); break;
			case 7: if (!s.g.Saves().empty()) s.g.Load(s.g.Saves()[r.Below(uint32_t(s.g.Saves().size()))].file); break;
			case 8: s.g.Cancel(); break;
			case 9: s.g.Escape(); break;
			case 10: s.g.Join("127.0.0.1:28498"); break;
			case 11: if (!s.g.Saves().empty() && r.Below(3) == 0) s.g.Remove(s.g.Saves()[r.Below(uint32_t(s.g.Saves().size()))].file); break;
			case 12: s.g.Leave(); break;
			case 13: if (s.g.Now()) s.g.Do(Rename(s, "Wild " + std::to_string(i))); break;
			default: Idle(s); break;
		}
		const int frames = int(r.Below(30));
		for (int k = 0; k < frames; k++) { s.Frame(0.05); if (r.Below(4) == 0) std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
		if (s.g.Number() != number) { number = s.g.Number(); worlds++; }
		if (s.g.Is().busy == GameLoop::Busy::No && !s.g.Now() && !Idle(s)) { Check(false, "no world"); return; }
		if (Now() - at > 60000) Check(false, "a click that takes long: " + std::to_string(what) + ", step " + std::to_string(i) + s.g.Is().text + s.All(), Now() - at);
	}
	Check(Idle(s), "in the end there is a world");
	const uint64_t print = s.Print();
	const bool touched = s.g.Touched();
	s.g.Quit();
	Check(Until({&s}, [&] { return s.g.MayClose(); }), "and it can close");
	const std::string from = s.g.From();
	std::printf("     %d worlds, %zu saved games, longest frame %.0f ms\n", worlds, s.g.Saves().size(), s.longest);
	Seat t(Folder(("wild" + std::to_string(seed)).c_str()));
	t.g.Start();
	Idle(t);
	Check(!touched || (t.g.From() == from && t.Print() == print), "the next evening begins where this one ended: " + from + ", " + t.g.From());
}

/** As the game in Unreal does it: steps on another thread beside the picture, while a third one reads the land all the time. */
struct Scene {
	Seat s;
	std::atomic<const rv::World *> seen{nullptr}; ///< What the picture shows.
	std::atomic<int> readers{0};
	std::atomic<bool> stop{false}, beside{false};
	std::atomic<int64_t> read{0};
	std::thread painter;
	int left = 0, surprises = 0, together = 0, alone = 0;
	explicit Scene(const fs::path &folder) : s(folder)
	{
		this->s.g.together.leaving = [this] {
			this->left++;
			if (this->beside) this->surprises++; // A world that goes during a step beside the picture would pull the land away from under it.
			this->seen = nullptr;
			while (this->readers > 0) std::this_thread::yield();
		};
		this->painter = std::thread([this] {
			double sum = 0;
			for (int i = 0; !this->stop; i++) {
				this->readers++;
				if (const rv::World *w = this->seen) { for (int k = 0; k < 50; k++) sum += w->land.Height((i * 37 + k * 91) % 1500 - 700, (i * 53 + k * 17) % 1500 - 700); this->read++; }
				this->readers--;
				std::this_thread::yield();
			}
			if (sum == 0.125) std::printf(" ");
		});
	}
	~Scene() { this->stop = true; this->painter.join(); }
	void Frame()
	{
		GameLoop &g = this->s.g;
		if (this->seen && this->seen != g.Now()) this->surprises++;
		this->seen = g.Now();
		if (g.Now() && g.Steady() && !g.Still()) {
			const rv::World *const before = g.Now();
			this->beside = true;
			std::thread([&] { this->s.Frame(World::STEP); }).join();
			this->beside = false;
			if (g.Now() != before) this->surprises++;
			this->together++;
		} else { this->s.Frame(0.02); this->alone++; }
	}
	bool Till(const std::function<bool()> &good) { for (const double end = Now() + 40000; Now() < end;) { this->Frame(); if (good()) return true; if (this->s.g.Still()) std::this_thread::sleep_for(std::chrono::milliseconds(1)); } return false; }
	bool Rests() { return this->Till([&] { return this->s.g.Now() && this->s.g.Is().busy == GameLoop::Busy::No && !this->s.g.Is().saving; }); }
	bool Runs(int steps) { const int64_t to = this->s.g.Now()->tick + steps; return this->Till([&] { return this->s.g.Now()->tick >= to; }); }
};
static void TestBeside()
{
	Scene a(Empty("beside")), b(Empty("beside2"));
	GameLoop &g = a.s.g;
	g.New(Small(6));
	Check(a.Rests() && a.Runs(60), "a new world, steps beside the picture");
	g.QuickSave();
	Check(a.Rests() && a.Runs(60), "saved while it goes on");
	uint32_t number = g.Number();
	g.QuickLoad();
	Check(a.Rests() && g.Number() != number && a.left == 1 && a.Runs(20), "loaded: the picture lets go once", a.left);
	g.ToMenu(); a.Frame();
	const int64_t tick = g.Now()->tick;
	for (int i = 0; i < 40; i++) a.Frame();
	Check(g.Still() && g.Now()->tick == tick, "no time in the menu");
	number = g.Number();
	g.Back();
	Check(a.Runs(20) && g.Number() == number, "back in the same world");
	/* Two computers. */
	Check(a.s.Press("Only to change when another program uses this number", "28483").empty(), "its own number");
	g.Host();
	const auto both = [&](const std::function<bool()> &good) { for (const double end = Now() + 40000; Now() < end;) { a.Frame(); b.Frame(); if (good()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(1)); } return false; };
	b.s.g.New(Small(7));
	Check(b.Rests() && b.Runs(5), "the other plays alone first");
	const int before = b.left;
	b.s.g.Join("127.0.0.1:28483");
	Check(both([&] { return b.s.g.together.Is() == Together::Role::Guest && b.s.g.Now() && b.s.g.Steady() && !b.s.g.Still(); }), "joined" + b.s.All());
	const int64_t from = b.s.g.Now() ? b.s.g.Now()->tick : 0;
	Check(both([&] { return b.s.g.Now() && b.s.g.Now()->tick > from + 40; }) && b.left == before + 1, "a guest runs beside its picture too", b.left - before);
	std::map<uint32_t, bool> heard;
	b.s.g.together.answered = [&](uint32_t n, const rv::Result &r) { heard[n] = r.ok; };
	b.s.g.Do({0, EconomyCommand{StartCompany{}}, b.s.g.together.Player()});
	Check(both([&] { return b.s.g.together.Company() != 0; }), "a company of its own");
	const Together::Answer sent = b.s.g.Do(Rename(b.s, "Beside the picture"));
	Check(sent.sent && both([&] { return heard.contains(sent.number); }) && heard[sent.number], "and hears what became of its command");
	g.Leave();
	g.ToMenu();
	b.s.g.Leave();
	Check(both([&] { return b.s.g.together.Is() == Together::Role::Alone && b.s.g.Is().busy == GameLoop::Busy::No; }), "left again" + b.s.All());
	b.Rests();
	g.Quit();
	Check(a.Till([&] { return g.MayClose(); }), "closes");
	std::printf("     %d steps beside the picture, %d frames without, the land read %lld times\n", a.together + b.together, a.alone + b.alone, (long long)(a.read + b.read));
	Check(a.surprises + b.surprises == 0 && a.read > 100 && b.read > 100, "the picture never looked at a world that was gone", a.surprises + b.surprises);
}

/** A world that was only ever saved by the game itself stays, also when other worlds come after it. */
static void TestLost()
{
	const fs::path folder = Empty("lost");
	auto of = [](const Seat &s, const std::string &company) { std::vector<const SavedGame *> out; for (const SavedGame &x : s.g.Saves()) if (x.card.company == company) out.push_back(&x); return out; };
	auto aside = [](const Seat &s) { int n = 0; for (const SavedGame &x : s.g.Saves()) n += x.put_aside; return n; };
	auto quit = [](Seat &s) { s.g.Quit(); Check(Until({&s}, [&] { return s.g.MayClose(); }, 40, 0), "it closes" + s.All()); };
	uint64_t first = 0;
	{
		Seat s(folder);
		s.g.Start(Small(9)); Idle(s);
		s.g.Do(Rename(s, "First"));
		Play(s, 60);
		s.g.together.Save(); Idle(s);
		s.g.Do(Rename(s, "First Evening")); // The same world, with another name.
		Play(s, 60);
		first = s.Print();
		quit(s);
		Check(aside(s) == 0, "one world alone puts nothing aside");
	}
	for (int evening = 2; evening <= 4; evening++) {
		Seat s(folder);
		if (evening == 3) { s.g.Start(); Idle(s); s.g.Continue(); } else s.g.Start(Small(uint32_t(8 + evening)));
		Idle(s);
		if (evening != 3) s.g.Do(Rename(s, evening == 2 ? "Other World" : "Third World"));
		for (int k = 0; k < 4; k++) { Play(s, 20); s.g.together.Save(); Idle(s); } // All its places are written over.
		Play(s, 20);
		quit(s);
		const auto left = of(s, "First Evening");
		Check(left.size() == 1 && left[0]->put_aside && left[0]->card.name.starts_with("Last game of First Evening, "), "evening " + std::to_string(evening) + ": the first world is still in the list: " + (left.empty() ? "" : left[0]->card.name), double(left.size()));
		Check(aside(s) == (evening == 4 ? 2 : 1), "and each world only once", aside(s));
	}
	{
		Seat s(folder);
		s.g.Start(); Idle(s);
		const auto left = of(s, "First Evening");
		if (left.empty()) return;
		const std::string file = left[0]->file;
		s.g.Load(file);
		Check(Until({&s}, [&] { return s.g.From() == file; }, 40, 0) && s.Print() == first, "it opens as it was");
		s.g.Back();
		Play(s, 40);
		quit(s);
		const auto now = of(s, "First Evening");
		Check(now.size() == 2 && !of(s, "Third World").empty() && !of(s, "Other World").empty(), "played on: all three worlds are there", double(now.size()));
		Check(now.size() == 2 && (now[0]->world == now[1]->world) && !now[0]->world.empty(), "and it is known as the same world");
	}
	{
		/* Again and again another world: the older one that was put aside goes when a newer one of that world does. */
		for (const char *who : {"Other World", "First Evening", "Other World", "First Evening"}) {
			Seat s(folder);
			s.g.Start(); Idle(s);
			const auto all = of(s, who);
			if (all.empty()) { Check(false, std::string(who) + " is gone"); return; }
			const std::string file = all[0]->file;
			s.g.Load(file);
			Until({&s}, [&] { return s.g.From() == file; }, 40, 0);
			s.g.Back();
			Play(s, 40);
			quit(s);
		}
		Seat s(folder);
		Check(aside(s) <= 3, "never more than one put aside for each world", aside(s));
		const auto one = of(s, "Other World");
		std::string file;
		for (const SavedGame *x : one) if (x->put_aside) file = x->file;
		if (!file.empty()) { s.g.Rename(file, "Mine"); for (const SavedGame &x : s.g.Saves()) if (x.card.name == "Mine") Check(!x.put_aside && !x.world.empty(), "with a name of the player it is the player's"); Check(s.g.Saves().size() > 1, "renamed" + s.All()); }
	}
}

/** A world that was only looked at leaves nothing behind, and another way from an older save is a world of its own. */
static void TestWays()
{
	const fs::path folder = Empty("ways");
	auto aside = [](const Seat &s) { std::vector<const SavedGame *> out; for (const SavedGame &x : s.g.Saves()) if (x.put_aside) out.push_back(&x); return out; };
	auto quit = [](Seat &s) { s.g.Quit(); Check(Until({&s}, [&] { return s.g.MayClose(); }, 40, 0), "it closes" + s.All()); };
	auto fill = [](Seat &s) { for (int k = 0; k < 4; k++) { Play(s, 20); s.g.together.Save(); Idle(s); } };
	auto load = [&](Seat &s, const std::string &name) { std::string file; for (const SavedGame &x : s.g.Saves()) if (x.card.name == name) file = x.file; s.g.Load(file); const bool ok = Until({&s}, [&] { return s.g.From() == file; }, 40, 0); Check(ok, name + " opens"); s.g.Back(); };
	for (int k = 0; k < 4; k++) {
		Seat s(folder);
		s.g.Start(Small(uint32_t(20 + k))); Idle(s);
		Play(s, 60);
		quit(s);
		Check(aside(s).empty(), "a world that nobody played in is not kept", double(aside(s).size()));
	}
	{
		Seat s(folder);
		s.g.Start(Small(9)); Idle(s);
		s.g.Do(Rename(s, "Two Ways")); Play(s, 40);
		s.g.Save("Early"); Idle(s);
		Play(s, 200);
		s.g.Save("Late"); Idle(s);
		load(s, "Early");
		Play(s, 30);
		load(s, "Early"); // Tried shortly, and thrown away.
		fill(s);
		Check(aside(s).empty(), "a short way is not kept by itself", double(aside(s).size()));
		load(s, "Early");
		Play(s, 3700);
		quit(s);
	}
	uint64_t ticks = 0;
	std::string way;
	{
		Seat s(folder);
		for (const SavedGame &x : s.g.Saves()) if (x.card.name == "Last game") { ticks = x.card.ticks; way = x.world; }
		for (const SavedGame &x : s.g.Saves()) if (x.card.name == "Late" || x.card.name == "Early") Check(x.world != way, "the other way is another world than " + x.card.name);
		s.g.Start(Small(12)); Idle(s);
		s.g.Do(Rename(s, "Somebody Else"));
		fill(s); Play(s, 20);
		quit(s);
		const auto kept = aside(s);
		Check(kept.size() == 1 && kept[0]->world == way && kept[0]->card.ticks == ticks && kept[0]->began > 0, "a longer way is kept", double(kept.size()));
	}
	{
		/* From the newest save of a way it goes on as the same world. */
		Seat s(folder);
		s.g.Start(); Idle(s);
		std::string late;
		for (const SavedGame &x : s.g.Saves()) if (x.card.name == "Late") late = x.world;
		load(s, "Late"); Play(s, 30);
		s.g.Save("Later"); Idle(s);
		for (const SavedGame &x : s.g.Saves()) if (x.card.name == "Later") Check(x.world == late && x.began == 0 && !x.idle, "the newest save goes on as the same world");
	}
}

/** Lessons and scenarios, from the main menu and from a game. */
static void TestBegin()
{
	Seat s(Empty("begin"));
	auto look = [&](Window window, uint32_t about, std::vector<uint64_t> picked = {}) { Ask a; a.window = window; a.about = about; a.picked = std::move(picked); auto likes = std::make_shared<Taste>(); likes->lessons = 1 << int(Lesson::Bus); a.taste = likes; const Sheet out = s.g.Make(a); if (const std::string bad = Wrong(out, a); !bad.empty()) Check(false, out.title + ": " + bad); return out; };
	auto press = [&](const Sheet &sheet, const std::string &text) { for (const Part &p : sheet.parts) for (const Button &b : p.buttons) if (b.text == text && b.enabled) { const Act a = b.Do({}); if (a.run && a.close) { a.run(); return b.input.need; } } Check(false, "no button " + text); return Need::COUNT; };
	s.g.Start();
	Idle(s);
	std::ifstream in(CHOICES);
	const std::string choices((std::istreambuf_iterator<char>(in)), {});
	size_t tiles = 0;
	for (const Window window : {Window::Lessons, Window::Tales}) for (const Part &p : look(window, 0).parts) for (const Button &b : p.buttons) { tiles++; if (choices.find(std::string("X(") + b.picture + ")") == std::string::npos) Check(false, std::string("no such picture: ") + b.picture); }
	Check(tiles == size_t(Lesson::COUNT) - 1 + Scenarios().size(), "a card with a picture for each lesson and each scenario", double(tiles));
	Keep(look(Window::Lessons, 0), "lessons"); Keep(look(Window::Lessons, uint32_t(Lesson::Signals)), "lessons-signals");

	/* A lesson. */
	Check(press(look(Window::Lessons, uint32_t(Lesson::Signals)), "Begin this lesson") == Need::Nothing, "a lesson begins from the menu with one click");
	Check(Idle(s) && !s.g.InMenu() && s.g.Teaching() == Lesson::Signals && s.g.Now()->Rail()->trains.size() == 2, "its world is there, with two trains" + s.All());
	Play(s, 20);
	Check(press(look(Window::Lessons, uint32_t(Lesson::Bus)), "Begin this lesson") == Need::Sure, "from a game it asks first");
	Check(Idle(s) && s.g.Teaching() == Lesson::Bus && s.g.Now()->Rail()->trains.empty() && s.g.Saves().size() == 1, "another lesson, and what was left behind is saved");

	/* The scenarios of the game. */
	for (uint32_t i = 1; i <= Scenarios().size(); i++) {
		const Scenario &x = Scenarios()[i - 1];
		const Sheet sheet = look(Window::Tales, i);
		Keep(sheet, std::string("tales-") + x.key);
		s.told.clear(); s.opened.clear();
		press(sheet, "Begin this scenario");
		Check(Idle(s) && s.g.Teaching() == Lesson::None && s.g.Now()->Tale().begun && s.g.Now()->Tale().title == x.title, std::string("the scenario begins: ") + x.title + s.All());
		Check(s.told == std::vector<std::string>{"A new world. Have a good time."} && s.opened == std::vector<Window>{Window::Story}, "nothing of it was refused, and its goals open" + s.All());
		Check(s.g.Now()->Money()->Today().year == x.year && int(s.g.Now()->Map()->Choices().climate) == int(x.climate) && s.g.Now()->Money()->companies.contains(1), "in its year and its land, with a company for the player");
		Play(s, 40);
	}

	/* One of the player. */
	s.g.Save("Scenario The old bridge");
	Idle(s);
	const uint64_t key = GameLoop::KeyOf("Scenario The old bridge");
	s.g.New(Small(5));
	Idle(s);
	size_t mine = 0;
	for (const Part &p : look(Window::Tales, 0).parts) if (p.kind == Part::Kind::Table) mine = p.rows.size();
	std::filesystem::copy_file(Folder("begin") / "Scenario The old bridge.riverfold", Folder("begin") / "Scenario From a friend.riverfold");
	for (const Part &p : look(Window::Tales, 0).parts) if (p.kind == Part::Kind::Table) Check(mine == 1 && p.rows.size() == 2, "a scenario from outside is in the list at once", double(p.rows.size()));
	const Sheet own = look(Window::Tales, 0, {key});
	Keep(own, "tales-own");
	press(own, "Begin this scenario");
	Check(Idle(s) && s.g.From() == "Scenario The old bridge" && s.g.Now()->Tale().begun, "a scenario of the player opens" + s.All());
}

} // namespace rvui

/** Megabytes that this program has asked for and not given back. 0: this system doesn't tell. The size of the program itself says less: free pieces between others stay with it. */
static double Holds()
{
#ifdef __GLIBC__
	const struct mallinfo2 m = mallinfo2();
	return double(m.uordblks + m.hblkhd) / 1e6;
#else
	return 0;
#endif
}
/** The same large game again and again, once with a stop halfway and twice with a new world in between: nothing of the old worlds stays. */
/** Behind the menu a copy of the world goes on, and the game of the player stays as it was. */
static void TestShow()
{
	using namespace rvui;
	const fs::path folder = Empty("show");
	fs::create_directories(folder);
	fs::copy_file(fs::path(DATA) / "version8_rich.save", folder / "rich.riverfold");
	Seat s(folder);
	int turns = 0;
	std::vector<int> land;
	s.g.turned = [&](const std::vector<int> &tiles) { turns++; land = tiles; };
	s.g.Start();
	Check(Until({&s}, [&] { return s.g.Shows(); }, 60, 0) && turns == 1 && land.empty(), "behind the menu a show begins");
	rv::World *own = s.g.Now(), *seen = s.g.Seen();
	const uint64_t print = own->Digest();
	const uint32_t number = s.g.Number();
	Check(own != seen && seen->Digest() == print, "it begins from where the game stands");
	s.longest = 0;
	Play(s, 6000);
	Check(seen == s.g.Seen() && seen->tick >= own->tick + 6000, "time runs in it", s.longest);
	Check(s.g.Now() == own && own->Digest() == print && !s.g.Touched() && s.g.Offers().at_once, "the game of the player does not move");
	/* The land that grew in the show must be drawn again. */
	std::map<int, TilePtr> was, is;
	for (const auto &[tile, now] : seen->land.Edited()) was[tile] = now;
	for (const auto &[tile, now] : own->land.Edited()) is[tile] = now;
	std::set<int> other;
	for (const auto &[tile, now] : was) if (auto i = is.find(tile); i == is.end() || i->second != now) other.insert(tile);
	for (const auto &[tile, now] : is) if (!was.contains(tile)) other.insert(tile);
	s.g.Continue();
	Check(s.g.Turns() && s.g.Number() == number && s.g.Is().busy == GameLoop::Busy::No, "continue goes straight in");
	s.Frame(0);
	Check(turns == 2 && !s.g.Shows() && !s.g.Turns() && s.g.Seen() == own && own->Digest() == print, "and the next picture shows the game as it was saved");
	Check(std::set<int>(land.begin(), land.end()) == other, "with all land that differs", double(other.size()));
	Play(s, 400);
	Check(own->tick > 400 && own->Digest() != print && s.g.Now() == own, "it goes on from there");
	s.g.ToMenu(); Play(s, 40);
	Check(!s.g.Shows(), "no show over a game that has begun");

	/* Another game, or a guest, while the show runs. */
	Seat t(folder);
	t.g.Start();
	Check(Until({&t}, [&] { return t.g.Shows(); }, 60, 0), "the menu again");
	t.g.New(Small(9));
	Check(Idle(t) && !t.g.Shows() && t.g.Seen() == t.g.Now() && t.g.Now()->Map()->Choices().seed == 9, "a new game ends the show");
	t.g.Load("rich");
	Check(Idle(t) && !t.g.Shows() && t.g.Seen() == t.g.Now(), "so does a saved one");
	Seat u(folder);
	u.g.Start();
	Check(Until({&u}, [&] { return u.g.Shows(); }, 60, 0), "and again");
	u.g.Quit();
	Check(Until({&u}, [&] { return u.g.MayClose(); }) && !u.g.Shows(), "quitting ends it, too");
}

static void TestMany()
{
	using namespace rvui;
	const fs::path folder = Empty("many");
	fs::create_directories(folder);
	fs::copy_file(fs::path(DATA) / "version8_rich.save", folder / "rich.riverfold");
	Seat s(folder);
	s.g.Start(); Idle(s); s.g.Load("rich"); Idle(s);
	Check(s.g.From() == "rich", "it opens" + s.All());
	s.g.QuickSave(); Idle(s);
	std::vector<double> held;
	const int times = std::getenv("RV_TIMES") ? std::atoi(std::getenv("RV_TIMES")) : 12;
	for (int k = 1; k <= times; k++) {
		Play(s, 60);
		const uint32_t number = s.g.Number();
		if (k % 4 == 0 && k < times) { NewWorld n; n.map.seed = 100 + k; n.map.width = n.map.depth = 4; s.g.New(std::move(n)); Check(Idle(s) && s.g.Number() != number, "a new world in between"); continue; }
		if (k % 4 == 2) s.g.ToMenu();
		s.g.QuickLoad();
		if (k % 4 == 3) { for (int i = 0; i < 5; i++) s.Frame(0); s.g.Cancel(); s.g.QuickLoad(); }
		Check(Idle(s) && s.g.Number() != number && s.g.From() == "quick" && !s.g.InMenu(), "loaded, time " + std::to_string(k));
		Play(s, 20);
		held.push_back(Holds());
	}
	std::string all;
	for (const double h : held) all += " " + std::to_string(int(h));
	Check(held.back() < held[0] * 1.05 + 5, "no old world stays, MB:" + all, held.back() - held[0]);
}

/** Saved games of older versions: each opens, by "Continue" and from the list, can be played and saved, and its own file is never touched. More of them: RV_OLDER names a folder. */
static void TestOlder()
{
	using namespace rvui;
	const fs::path folder = Empty("older");
	fs::create_directories(folder);
	auto bytes = [](const fs::path &p) { std::ifstream in(p, std::ios::binary); return std::vector<char>((std::istreambuf_iterator<char>(in)), {}); };
	std::map<std::string, std::vector<char>> before; // By the name of the file in the folder.
	auto put = [&](const fs::path &from, const std::string &as) { fs::copy_file(from, folder / (as + ".riverfold")); before[as] = bytes(from); };
	std::vector<fs::path> all;
	for (const char *name : {"version3.save", "version5.save", "version6.save", "version7.save", "version7_rich.save", "version8_rich.save"}) if (fs::exists(fs::path(DATA) / name)) all.push_back(fs::path(DATA) / name);
	if (const char *more = std::getenv("RV_OLDER")) for (const auto &f : fs::directory_iterator(more)) all.push_back(f.path());
	Check(all.size() >= 3, "there are older games", double(all.size()));
	for (const fs::path &f : all) put(f, "My game " + f.stem().string());
	/* As an older version leaves them: the newest is an autosave, and there are a quick save and a last game. */
	put(all[0], "quick"); put(all[1], "last game"); put(all[2], "autosave-2");
	const auto now = fs::file_time_type::clock::now();
	for (const auto &[name, b] : before) fs::last_write_time(folder / (name + ".riverfold"), now - std::chrono::hours(name == "autosave-2" ? 1 : 5));
	auto same = [&](const std::string &name) { return bytes(folder / (name + ".riverfold")) == before[name]; };
	auto old = [&](const std::string &name) { return bytes(folder / (name + ".riverfold.old")) == before[name]; };
	{
		Seat s(folder);
		int good = 0;
		for (const SavedGame &g : s.g.Saves()) good += g.problem.empty();
		Check(good == int(before.size()), "the list knows them all", good);
		s.g.Start();
		Idle(s);
		s.g.Continue();
		Check(Idle(s) && s.g.From() == "autosave-2", "continue opens the newest" + s.All());
		Play(s, 40);
		s.g.Quit();
		Check(Until({&s}, [&] { return s.g.MayClose(); }, 60, 0), "and the evening ends");
	}
	Check(same("autosave-2"), "its file stays as it was");
	Check(!same("last game") && old("last game"), "the last game of before is kept beside the new one");
	for (const fs::path &f : all) {
		const std::string name = "My game " + f.stem().string();
		Seat s(folder);
		s.g.Start();
		Idle(s);
		s.told.clear();
		s.g.Load(name);
		Check(Until({&s}, [&] { return s.g.From() == name && s.g.Is().busy == GameLoop::Busy::No; }, 60, 0), name + " opens" + s.All());
		const uint64_t print = s.Print();
		Play(s, 40);
		Check(s.Print() != print, name + ": time goes on");
		s.g.together.Save(); // As it does by itself.
		Check(Idle(s) && s.g.From().starts_with("autosave"), name + ": saved by itself, in " + s.g.From());
		s.g.QuickSave();
		Idle(s);
		s.g.Save(name);
		Idle(s);
		Check(same(name), name + ": its own file stays as it was");
		Play(s, 5);
		const uint64_t last = s.Print();
		s.g.Save("Again " + f.stem().string());
		Idle(s);
		s.g.Load(name); // Another one between, so that it is really read again.
		Until({&s}, [&] { return s.g.From() == name; }, 60, 0);
		s.g.Load("Again " + f.stem().string());
		Check(Until({&s}, [&] { return s.g.From() != name; }, 60, 0) && s.Print() == last, name + ": saved by this version, it is the same game" + s.All());
	}
	for (const auto &[name, b] : before) if (name.starts_with("My game")) Check(same(name), name + " is still what it was");
}

int main(int argc, char **argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	using namespace rvui;
	const std::pair<const char *, std::function<void()>> parts[] = {{"show", TestShow}, {"alone", TestAlone}, {"begin", TestBegin}, {"together", TestTogether}, {"addons", TestAddOns}, {"saves", TestSaves}, {"beside", TestBeside}, {"lost", TestLost}, {"ways", TestWays}, {"older", TestOlder}, {"many", TestMany}, {"wild1", [] { TestWild(1); }}, {"wild2", [] { TestWild(2); }}, {"wild3", [] { TestWild(3); }}};
	for (const auto &[name, run] : parts) if (argc < 2 || !std::strcmp(argv[1], name)) run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
