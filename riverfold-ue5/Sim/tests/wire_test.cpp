// Riverfold: real lines, inside one computer. See Docs/connection.md.
#include "common.h"
#include "rv/multiplayer.h"
#include "rv/wire.h"

namespace on = rv::online;
using Bytes = std::vector<uint8_t>;

struct Here {
	on::Wire wire;
	std::vector<uint32_t> lines;
	std::string address, why;
	Bytes got;
	int gone = 0;
	void Poll()
	{
		this->wire.Poll({[this](uint32_t l, std::string a) { this->lines.push_back(l); this->address = a; },
			[this](uint32_t, const uint8_t *b, size_t n) { this->got.insert(this->got.end(), b, b + n); },
			[this](uint32_t, std::string w) { this->gone++; this->why = w; }});
	}
};
static bool Until(const std::function<bool()> &good, double seconds = 15)
{
	for (const double end = Now() + seconds * 1000; Now() < end;) { if (good()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
	return good();
}

static void TestAddresses()
{
	std::string h;
	uint16_t p = 0;
	Check(on::ReadAddress(" 192.168.1.20 ", h, p) && h == "192.168.1.20" && p == on::PORT, "an address without a port");
	Check(on::ReadAddress("house.example:28471", h, p) && h == "house.example" && p == 28471, "a name with a port");
	Check(on::ReadAddress("[fe80::1]:99", h, p) && h == "fe80::1" && p == 99 && on::ReadAddress("::1", h, p) && h == "::1" && p == on::PORT, "new addresses");
	int wrong = 0;
	for (const char *t : {"", "  ", ":80", "a:", "a:0", "a:70000", "a:1x", "a b", "[::1", "[::1]x", "[::1]:", "a/b", "[]", "a:-1", "nonsense::"}) wrong += on::ReadAddress(t, h, p);
	Check(wrong == 0, "what is no address is refused", wrong);
}

static void TestLines()
{
	Here a, b;
	Check(a.wire.Listen(0).empty() && a.wire.Port() != 0, "a free port", a.wire.Port());
	const std::string there = "127.0.0.1:" + std::to_string(a.wire.Port());
	const uint32_t line = b.wire.Dial(there);
	Check(Until([&] { a.Poll(); b.Poll(); return !a.lines.empty() && !b.lines.empty(); }) && a.address == "127.0.0.1", "a line, and the old way to write an address: " + a.address);
	/* Much at once, in odd pieces, while the other side does not look for a while. */
	Bytes much(40'000'000);
	for (size_t i = 0; i < much.size(); i++) much[i] = uint8_t(i * 2654435761u >> 24);
	Random r{5};
	const double t = Now();
	for (size_t at = 0; at < much.size();) { const size_t n = std::min<size_t>(much.size() - at, 1 + r.Below(r.Below(4) ? 90000 : 9)); a.wire.Send(a.lines[0], Bytes(much.begin() + ptrdiff_t(at), much.begin() + ptrdiff_t(at + n))); at += n; }
	Check(Now() - t < 2000, "sending does not wait for the other side, ms", Now() - t);
	std::this_thread::sleep_for(std::chrono::milliseconds(300));
	b.Poll();
	Check(b.got.size() < 2 * on::Wire::MOST_UNREAD, "the other side takes no more than it can keep, MB", double(b.got.size()) / 1e6);
	Check(Until([&] { b.Poll(); return b.got.size() >= much.size(); }) && b.got == much, "all bytes arrive in order, ms", Now() - t);
	/* What was sent just before closing still arrives. */
	b.got.clear();
	a.wire.Send(a.lines[0], Bytes(3'000'000, 7));
	a.wire.Close(a.lines[0]);
	Check(Until([&] { a.Poll(); b.Poll(); return b.gone > 0; }) && b.got.size() == 3'000'000 && a.gone == 0, "the last words arrive before the line ends", double(b.got.size()));
	b.wire.Send(line, {1, 2, 3});
	b.wire.Close(line);
	b.wire.Close(999);
	/* Wrong calls. */
	b.gone = 0;
	b.wire.Dial("nonsense nonsense");
	Check(Until([&] { b.Poll(); return b.gone == 1; }) && b.why.find("not an address") != std::string::npos, b.why);
	const uint16_t port = a.wire.Port();
	Here c;
	Check(!c.wire.Listen(port).empty(), "a port can be used once");
	a.wire.Tell(); b.wire.Tell();
	a.wire.Deaf();
	b.lines.clear(); b.why = "nothing was told.";
	const double called = Now();
	b.wire.Dial(there);
	const bool told = Until([&] { b.Poll(); return b.gone == 2; }, 20);
	for (const std::string &step : a.wire.Steps()) std::printf("      closing: %s\n", step.c_str());
	for (const std::string &step : b.wire.Steps()) std::printf("      calling: %s\n", step.c_str());
	Check(told && b.lines.empty() && b.why.find("Nobody answers") != std::string::npos, "a closed game: " + b.why + " Times connected: " + std::to_string(b.lines.size()) + ", ms", Now() - called);
	Check(a.wire.Listen(port).empty(), "the port is free again");
	/* A slow side that never looks. */
	b.lines.clear(); a.lines.clear(); a.gone = 0;
	b.wire.Dial(there);
	Until([&] { a.Poll(); b.Poll(); return !a.lines.empty() && !b.lines.empty(); });
	for (int i = 0; i < 130 && !a.lines.empty(); i++) a.wire.Send(a.lines[0], Bytes(1'000'000));
	Check(Until([&] { a.Poll(); return a.gone == 1; }), a.why);
}

static void TestFinding()
{
	on::Beacon beacon;
	const std::string problem = beacon.Begin(28479);
	Check(problem.empty(), "a game can be found " + problem);
	on::Finder finder;
	on::Notice n{"The valley", "test", "8 km", 2, 16, true, 28479, ""};
	double asked = -1e9;
	auto look = [&](bool answer) { if (Now() - asked > 200) { finder.Look(28479); asked = Now(); } if (answer) beacon.Update(n); finder.Update(0.002); };
	Check(Until([&] { look(true); return !finder.Found().empty(); }) && finder.Found()[0].name == "The valley" && finder.Found()[0].players == 2 && finder.Found()[0].password, "a game at home is found");
	n.players = 3;
	Check(Until([&] { look(true); return finder.Found()[0].players == 3; }), "and what changes there is seen");
	/* The name has to be found by its address. */
	std::string h;
	uint16_t p = 0;
	Check(on::ReadAddress(finder.Found()[0].address, h, p) && p == 28479, finder.Found()[0].address);
	Check(finder.Update(8) && finder.Found().empty(), "who does not answer any more goes away");
	/* Numbers that no game has: that card is not shown. */
	n.players = -2057; n.most = 0;
	Check(!Until([&] { look(true); return !finder.Found().empty(); }, 1.5), "a card with impossible numbers is left out");
	n.players = 2; n.most = 16;
	Check(Until([&] { look(true); return !finder.Found().empty(); }), "a right one comes back");
}

/** A host and a guest that only know each other over a real line. */
static void TestGame()
{
	MapChoices choices;
	choices.seed = 12; choices.width = choices.depth = 2;
	NewGame g;
	g.map = MapPlan::Make(choices, Threads);
	g.settings[Setting::Unlimited] = 1;
	on::Wire here, there;
	here.Listen(0);
	std::vector<std::thread> beside;
	const on::Aside aside = [&](std::function<void()> w) { beside.emplace_back(std::move(w)); };
	{
		on::Host host(std::make_unique<World>(g, Threads), "1", "Joris", {[&](uint32_t l, Bytes b) { here.Send(l, std::move(b)); }, [&](uint32_t l) { here.Close(l); }}, Threads, aside);
		host.Password("open sesame", 1000);
		const uint32_t line = there.Dial("localhost:" + std::to_string(here.Port()));
		on::Guest guest("1", "Anna", [&](Bytes b) { there.Send(line, std::move(b)); }, Threads, aside, {}, 1000);
		guest.Password("open sesame");
		int done = 0;
		guest.on_done = [&](const Command &, const Result &r, uint32_t mine) { done += mine && r.ok; };
		auto frame = [&] {
			here.Poll({[&](uint32_t l, std::string a) { host.Connected(l, a); }, [&](uint32_t l, const uint8_t *b, size_t n) { host.Received(l, b, n); }, [&](uint32_t l, std::string) { host.Gone(l); }});
			there.Poll({{}, [&](uint32_t, const uint8_t *b, size_t n) { guest.Received(b, n); }, [&](uint32_t, std::string) { guest.Gone(); }});
			host.Update(0.002); guest.Update(0.002);
		};
		Check(Until([&] { frame(); return guest.Stands() == on::Guest::State::Playing; }, 60), "a guest comes in over a real line: " + guest.Text());
		guest.Do({0, EconomyCommand{StartCompany{}}});
		Random r{3};
		for (int i = 0; i < 40; i++) { const double x = r.Below(1300) - 650.0, y = r.Below(1300) - 650.0; guest.Do(Line(i % 2 ? Kind::Track : Kind::Road, {x, y}, {x + 120, y + 40})); }
		Until([&] { frame(); return guest.Hoped().empty() && host.Now().tick > 100; }, 60);
		host.Look({on::Manage::What::Pause, 0, 1, "", {}});
		Until([&] { frame(); return guest.Room().paused && guest.Now()->tick == host.Now().tick; });
		Check(done > 3 && guest.Now() && guest.Now()->Digest() == host.Now().Digest(), "both have the same world, commands done", done);
		host.Close("Good night.");
		Check(Until([&] { frame(); return guest.Stands() == on::Guest::State::Ended; }) && guest.Text().find("Good night.") != std::string::npos, guest.Text());
	}
	for (std::thread &t : beside) t.join();
}

int main()
{
	TestAddresses();
	TestLines();
	TestFinding();
	TestGame();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
