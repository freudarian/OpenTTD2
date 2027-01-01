// Riverfold: asking a router to let friends in. The router is a pretended one, inside this computer.
#include "common.h"
#include "pretend_router.h"
#include <functional>

using pretend::Home;
using pretend::Router;
using rv::online::IsPublic;
using State = Router::State;

static bool Until(const std::function<bool()> &good, double seconds = 12)
{
	for (const double end = Now() + seconds * 1000; Now() < end;) { if (good()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
	return good();
}

/** Several at a time may say how it went. */
static void Sure(bool ok, const std::string &what, double number = 0) { static std::mutex one; std::lock_guard hold(one); Check(ok, what, number); }
static Router::Answer Answered(Router &r) { Until([&] { return r.Now().state != State::Asking; }); return r.Now(); }

/** Asks such a router, and then ends it again. */
static void Try(const std::string &name, pretend::Kind kind, State state, const std::string &four, bool six = false)
{
	Home home(kind);
	Router r;
	Sure(r.Now().state == State::Idle && !r.Now().Reached(), name + ": nobody has asked");
	r.Ask(28477, home.Where(six ? "2a02:a450:1:2::3" : ""));
	Sure(r.Now().state == State::Asking, name + ": it does not wait");
	const double began = Now();
	const Router::Answer a = Answered(r);
	const bool right = a.state == state && (four == "?" ? !a.four.empty() && a.four != kind.outside + ":28477" : a.four == four);
	Sure(right, name + ": state " + std::to_string(int(a.state)) + ", address " + a.four + ", ms", Now() - began);
	Sure(home.Opened().size() == size_t(state == State::Open), name + ": ports open", double(home.Opened().size()));
	if (state == State::Open) Sure(a.four.ends_with(":" + std::to_string(*home.Opened().begin())), name + ": the address has the port that is open");
	Sure(a.six_open == six && a.six == (six ? "[2a02:a450:1:2::3]:28477" : "") && home.Holes() == size_t(six), name + ": the new address " + a.six);
	r.Stop();
	Sure(Until([&] { return home.Opened().empty() && !home.Holes(); }, 3) && r.Now().state == State::Idle, name + ": it ends what it opened");
}

static void TestWays()
{
	const std::string at = "203.0.113.7:28477";
	std::vector<std::thread> all;          // Side by side: each waits for a router most of the time.
	pretend::Kind k;
	all.emplace_back(Try, "no answer", k, State::Silent, "", false);
	k.pcp = true; all.emplace_back(Try, "PCP", k, State::Open, at, false);
	k.outside = "100.72.1.9"; all.emplace_back(Try, "behind the provider", k, State::Shared, "", false);
	k.outside = "192.168.1.3"; all.emplace_back(Try, "behind another router", k, State::Shared, "", false);
	k = {}; k.pmp = true; all.emplace_back(Try, "NAT-PMP", k, State::Open, at, false);
	k = {}; k.upnp = true; all.emplace_back(Try, "UPnP", k, State::Open, at, false);
	k.pieces = true; k.wall = true; all.emplace_back(Try, "UPnP in pieces, with a wall", k, State::Open, at, true);
	k = {}; k.upnp = k.for_ever = true; all.emplace_back(Try, "only for ever", k, State::Open, at, false);
	k = {}; k.upnp = k.taken = true; all.emplace_back(Try, "the port is in use", k, State::Open, "?", false);
	k = {}; k.upnp = k.refuses = true; all.emplace_back(Try, "it may not", k, State::Silent, at, false);
	k = {}; k.upnp = k.elsewhere = true; all.emplace_back(Try, "a page on another computer", k, State::Silent, "", false);
	k = {}; k.pcp = k.upnp = k.wall = true; all.emplace_back(Try, "PCP and a wall", k, State::Open, at, true);
	for (std::thread &t : all) t.join();
}

/** A new wish before the old one is ready, and the end of the program. */
static void TestEnding()
{
	pretend::Kind k;
	k.upnp = true;
	Home home(k);
	{
		Router r;
		r.Ask(28477, home.Where());
		r.Stop();
		r.Ask(28477, home.Where());
		Check(Answered(r).state == State::Open && home.Opened().size() == 1, "asked again at once");
	}
	Check(home.Opened().empty(), "the end of the game ends it too");
	const double began = Now();
	{ Router r; r.Ask(28477, {"127.0.0.1", 9, 9, ""}); }
	Check(Now() - began < 2000, "ending does not wait for a silent router, ms", Now() - began);
}

static void TestPublic()
{
	int good = 0, bad = 0;
	for (const char *a : {"203.0.113.7", "100.63.1.1", "100.128.0.1", "172.32.0.1", "[2a02:a450::1]:28470", "2001:1c00::5"}) good += IsPublic(a);
	for (const char *a : {"", "192.168.1.1", "10.0.0.1", "172.16.0.1", "100.64.0.1", "100.127.255.1", "127.0.0.1", "169.254.1.1", "0.0.0.0", "239.1.1.1", "fe80::1", "fd00::1", "::1", "2002:5411::1", "2001:0:1::1", "house.example"}) bad += IsPublic(a);
	Check(good == 6 && bad == 0, "addresses that hold everywhere", good * 100 + bad);
}

int main()
{
	TestPublic();
	TestWays();
	TestEnding();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
