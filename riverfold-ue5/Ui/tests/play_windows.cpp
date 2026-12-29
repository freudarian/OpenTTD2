// Riverfold: two copies of the whole of playing together, over a real line inside this computer, used only through their windows.
#include "look.h"
#include "rvui/together.h"

namespace rvui {

static bool Until(const std::function<bool()> &good, double seconds = 30)
{
	for (const double end = Now() + seconds * 1000; Now() < end;) { if (good()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
	return good();
}
struct Player {
	Together t{"test 1", Threads};
	std::vector<std::string> told;
	int fresh = 0, done = 0, kept = 0;
	Player()
	{
		this->t.tell = [this](std::string s) { this->told.push_back(s); };
		this->t.fresh = [this] { this->fresh++; };
		this->t.done = [this](const Command &, const Result &r, bool mine) { this->done += mine && r.ok; };
		this->t.keep = [this](std::shared_ptr<const Frozen>, std::vector<uint8_t>) { this->kept++; };
	}
	Ask For(Window w) { Ask a; a.window = w; a.company = this->t.Company(); a.player = this->t.Player(); a.count = 10; return a; }
	Sheet See(Window w, bool show = false, const std::string &name = "")
	{
		const Ask a = this->For(w);
		const Sheet s = this->t.Make(a);
		const std::string bad = Wrong(s, a);
		if (!bad.empty() || s.gone) Check(false, "window " + std::to_string(int(w)) + ": " + bad);
		if (show) Show(s);
		if (!name.empty()) Keep(s, name);
		return s;
	}
	/** Clicks. Gives what went wrong. */
	std::string Press(Window w, const std::string &text, const Given &g = {}, uint64_t row = 0)
	{
		const Sheet s = this->See(w);
		for (const Part &p : s.parts) {
			std::vector<const Button *> all;
			if (!row) for (const Button &b : p.buttons) all.push_back(&b);
			for (const Row &r : p.rows) if (row && r.key == row) for (const Button &b : r.buttons) all.push_back(&b);
			for (const Button *b : all) if (b->text == text || b->icon == text || b->tip == text) {
				if (!b->enabled) return b->why;
				const Act a = b->Do(g);
				if (a.run) if (std::string no = a.run(); !no.empty()) return no;
				for (const Command &c : a.commands) if (const auto r = this->t.Do(c); !r.sent && !r.result.ok) return r.result.message;
				return "";
			}
		}
		return "no button " + text;
	}
};
static Given Text(const std::string &t) { Given g; g.text = t; return g; }

static void TestPlay()
{
	auto world = Busy(1, 2, 4);
	auto anna = std::make_unique<Player>(), bob = std::make_unique<Player>();
	Player &a = *anna;
	auto frame = [&](double seconds = 0.004) { a.t.Update(seconds); if (bob) bob->t.Update(seconds); };
	a.See(Window::Play, true);
	Check(!a.Press(Window::Play, "Open").empty(), "nothing to open yet");
	Check(a.Press(Window::Play, "How others see you", Text("Anna")).empty(), "a name");
	Check(bob->Press(Window::Play, "How others see you", Text("Bob")).empty() && !bob->Press(Window::Play, "How others see you", Text("")).empty(), "another name, and not an empty one");
	a.t.Begin(std::move(world), 1);
	Check(a.fresh == 1 && a.t.Now() && a.t.Is() == Together::Role::Alone, "a game alone");
	const uint64_t tick = a.t.Now()->tick;
	Until([&] { frame(); return a.t.Now()->tick >= tick + 5; });
	Check(a.t.Now()->tick >= tick + 5, "time runs");
	Given port;
	port.number = 28475;
	Check(a.Press(Window::Play, "Only to change when another program uses this number", port).empty() && a.Press(Window::Play, "Name of the game", Text("x")).size(), "a port");
	Check(a.Press(Window::Play, "The name of the game, for who looks for it", Text("The valley")).empty(), "a name for the game");
	Check(a.Press(Window::Play, "Only who knows the password can come in. Empty: none", Text("sesame")).empty(), "a password");
	const std::string no = a.Press(Window::Play, "Open");
	Check(no.empty() && a.t.Is() == Together::Role::Open, "the game is open " + no);
	a.See(Window::Play, true, "play-open");

	/* Bob finds it with the port that he has chosen too. */
	bob->Press(Window::Play, "Only to change when another program uses this number", port);
	const std::string never = bob->Press(Window::Play, "Join a game by its address, such as 192.168.1.20", Text("a b"));
	Check(!never.empty() && bob->t.Is() == Together::Role::Nothing, never);
	Check(bob->Press(Window::Play, "Join a game by its address, such as 192.168.1.20", Text("127.0.0.1:28475")).empty(), "knocking");
	Until([&] { frame(); return bob->Press(Window::Play, "Password", Text("wrong")).empty(); });
	Until([&] { frame(); return bob->t.Is() == Together::Role::Nothing; });
	Check(bob->t.Is() == Together::Role::Nothing && !bob->told.empty(), "a wrong password: " + (bob->told.empty() ? "" : bob->told.back()));
	bob->See(Window::Play, true, "play-join");
	bob->Press(Window::Play, "Join a game by its address, such as 192.168.1.20", Text("127.0.0.1:28475"));
	Until([&] { frame(); return bob->Press(Window::Play, "Password", Text("sesame")).empty(); });
	bob->See(Window::Play, true, "play-joining");
	Until([&] { frame(); return bob->t.Is() == Together::Role::Guest && bob->t.Now() && bob->t.Hoped().empty() && bob->t.Status().empty(); }, 60);
	Check(bob->t.Is() == Together::Role::Guest && bob->t.Now(), "Bob is in " + bob->t.Status());
	Check(bob->fresh == 1 && bob->t.Company() == 0, "and watches");
	for (Window w : {Window::Play, Window::Players, Window::Chat, Window::HouseRules}) { a.See(w); bob->See(w); }

	/* A company, its door, and changing places. */
	Check(bob->Press(Window::Players, "New company").empty(), "asking for a company");
	Until([&] { frame(); return bob->t.Company() != 0 && bob->done; }, 5);
	const uint8_t his = bob->t.Company();
	Check(his > 1 && bob->done == 1, "Bob has a company, and " + std::to_string(bob->done) + " answers", his);
	Check(bob->Press(Window::Players, "With a password", Text("rails")).empty(), "a door with a password");
	auto door = [&](uint8_t c) { const Sheet s = a.See(Window::Players); for (const Row &r : s.parts.at(2).rows) if (r.key == c) return r.cells.at(2).text; return std::string(); };
	Until([&] { frame(); return door(his) == "With a password"; });
	Check(door(his) == "With a password", "Anna sees it: " + door(his));
	a.See(Window::Players, true, "players-host");
	bob->See(Window::Players, true, "players-guest");
	Check(bob->Press(Window::Players, "Only watch").empty() && Until([&] { frame(); return bob->t.Company() == 0; }), "only watching");
	Check(bob->Press(Window::Players, "Join", Text(""), his).empty() && Until([&] { frame(); return bob->t.Company() == his; }), "and back again");

	/* Talking. */
	bob->Press(Window::Chat, "Say something", Text("Hello Anna"));
	Until([&] { frame(); return a.t.Unread() > 0; });
	Check(a.t.Unread() == 1, "Anna has a message", a.t.Unread());
	Given here;
	here.place = {120, -300};
	a.Press(Window::Chat, "Point", here);
	Until([&] { frame(); return bob->t.Unread() > 0; });
	const Sheet talk = bob->See(Window::Chat, true, "chat");
	Check(talk.parts.at(1).rows.back().act && std::abs(talk.parts[1].rows.back().act->look->p.x - 120) < 0.01, "a place to look at");
	a.See(Window::Chat);
	Check(a.t.Unread() == 0, "Anna has read it");
	a.Press(Window::Players, "Don't show what Bob writes", {}, 2);
	bob->Press(Window::Chat, "Say something", Text("Anybody?"));
	for (int i = 0; i < 60; i++) { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
	Check(a.t.Unread() == 0, "Anna does not hear Bob now", a.t.Unread());

	/* The rules. */
	Check(!bob->Press(Window::HouseRules, "Pause").empty(), "Bob cannot pause");
	Check(a.Press(Window::HouseRules, "Of the manager", Text("boss")).empty() && bob->Press(Window::Players, "Look after this game", Text("boss")).empty(), "but he may learn how");
	Until([&] { frame(); return bob->Press(Window::HouseRules, "Pause").empty(); });
	Until([&] { frame(); return a.t.Paused(); });
	Check(a.t.Paused(), "now he can");
	Until([&] { frame(); return bob->t.Paused() && bob->t.Now()->tick == a.t.Now()->tick; });
	Check(bob->t.Now()->Digest() == a.t.Now()->Digest(), "both worlds are the same");
	a.See(Window::HouseRules, true, "rules");
	Check(a.Press(Window::HouseRules, "Wait for who joins").empty(), "a rule");
	Check(a.Press(Window::HouseRules, "Save").empty() && a.kept == 1, "saving", a.kept);
	bob->t.Pause(false);
	Until([&] { frame(); return !a.t.Paused(); });
	Check(!a.t.Paused(), "time runs again");

	/* What is remembered. */
	const std::vector<uint8_t> file = bob->t.Remember();
	std::vector<uint8_t> broken = file;
	broken[broken.size() / 2] ^= 1;
	Together other("test 1", Threads);
	Check(other.Recall(file) && other.Remember() == file && !other.Recall(broken), "names and tickets are remembered");
	for (const std::string word : {"sesame", "boss", "rails"}) Check(std::search(file.begin(), file.end(), word.begin(), word.end()) == file.end(), "without the password " + word);

	/* Leaving, and coming back as the same player. */
	bob = std::make_unique<Player>();
	bob->t.Recall(file);
	Until([&] { frame(); return a.See(Window::Players).parts.at(1).rows.size() == 1; });
	bob->See(Window::Play, true, "play-known");
	Check(bob->Press(Window::Play, "Come back", {}, 1).empty(), "coming back");
	Until([&] { frame(); return bob->Press(Window::Play, "Password", Text("sesame")).empty(); });
	Until([&] { frame(); return bob->t.Is() == Together::Role::Guest && bob->t.Company() == his; }, 60);
	Check(bob->t.Company() == his, "he has his company again", bob->t.Company());
	a.Press(Window::Play, "Close for others");
	Until([&] { frame(); return bob->t.Is() == Together::Role::Guest && !bob->told.empty(); });
	Check(a.t.Is() == Together::Role::Alone && !bob->told.empty(), bob->told.empty() ? "" : bob->told.back());
	bob->See(Window::Play, true, "play-ended");
	Check(!bob->t.Do({0, EconomyCommand{Borrow{}}}).result.ok, "nothing more can be done there");
	const std::string alone = bob->Press(Window::Play, "Go on alone");
	Check(alone.empty() && bob->t.Is() == Together::Role::Alone && bob->t.Company() == his && bob->t.Do({0, EconomyCommand{Borrow{}}}).result.ok, "but Bob can go on alone " + alone);
}

} // namespace rvui

int main()
{
	rvui::TestPlay();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
