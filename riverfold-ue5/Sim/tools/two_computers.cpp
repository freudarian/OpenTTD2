// Riverfold: one game on two computers, without a picture. See Docs/connection.md.
//   rv_together host [minutes] [kilometres] [port] [password]    on the first computer
//   rv_together find                                             on the second one: which games are there?
//   rv_together guest ADDRESS [password]                         on the second one
// The guest builds and talks. At the end everybody stands still, and the fingerprints of the whole worlds are compared.
#include "rv/multiplayer.h"
#include "rv/wire.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

using namespace rv;
namespace on = rv::online;
static const char *VERSION = "two computers 1";
static const std::string MARK = "my world: ";

static void Threads(int count, const std::function<void(int)> &work)
{
	const int most = std::max(1, std::min<int>(8, int(std::thread::hardware_concurrency())));
	if (count < 8 || most == 1) { for (int i = 0; i < count; i++) work(i); return; }
	std::atomic<int> next = 0;
	std::vector<std::thread> pool;
	for (int t = 0; t < most; t++) pool.emplace_back([&] { for (int i; (i = next++) < count;) work(i); });
	for (std::thread &t : pool) t.join();
}

/** Work beside the game. All of it is finished before the program ends. */
struct Beside {
	std::vector<std::thread> threads;
	on::Aside Give() { return [this](std::function<void()> work) { this->threads.emplace_back(std::move(work)); }; }
	~Beside() { for (std::thread &t : this->threads) t.join(); }
};

/** Runs something about sixty times in a second, and tells how long it was since the last time. */
struct Frames {
	using Clock = std::chrono::steady_clock;
	Clock::time_point last = Clock::now();
	double time = 0, told = 0;
	double Next()
	{
		std::this_thread::sleep_until(this->last + std::chrono::milliseconds(16));
		const Clock::time_point now = Clock::now();
		const double seconds = std::chrono::duration<double>(now - this->last).count();
		this->last = now; this->time += seconds;
		return seconds;
	}
	bool Tell(double every) { if (this->time - this->told < every) return false; this->told = this->time; std::fflush(stdout); return true; }
};

static int SizeOf(int wish) { int size = 2; while (size < wish && size < 32) size *= 2; return size; } ///< A region is 2, 4, 8, 16 or 32 km.

static int RunHost(double minutes, int kilometres, uint16_t port, const std::string &password)
{
	std::printf("Making a region of %d km.\n", kilometres); std::fflush(stdout);
	MapChoices choices;
	choices.seed = 1926; choices.width = choices.depth = kilometres;
	NewGame game;
	game.map = MapPlan::Make(choices, Threads);
	game.settings[Setting::Unlimited] = 1;
	on::Wire wire;
	if (const std::string problem = wire.Listen(port); !problem.empty()) { std::printf("%s\n", problem.c_str()); return 2; }
	on::Beacon beacon;
	if (const std::string problem = beacon.Begin(wire.Port()); !problem.empty()) std::printf("This game cannot be found by looking for it: %s\n", problem.c_str());
	Beside beside;
	on::Host host(std::make_unique<World>(game, Threads), VERSION, "Host", {[&](uint32_t line, std::vector<uint8_t> b) { wire.Send(line, std::move(b)); }, [&](uint32_t line) { wire.Close(line); }}, Threads, beside.Give());
	if (!password.empty()) host.Password(password);
	std::printf("Open on port %d. On the other computer: rv_together find\n", int(wire.Port())); std::fflush(stdout);
	Frames frames;
	int commands = 0, equal = 0, others = 0;
	double still = -1, played = 0;
	uint64_t mine = 0;
	host.on_done = [&](const Command &, const Result &r, uint32_t) { commands += r.ok; };
	host.on_chat = [&](const on::Chat &c) {
		if (!c.text.starts_with(MARK)) { std::printf("  %s: %s\n", c.name.c_str(), c.text.c_str()); return; }
		if (still < 0) return;
		const bool same = c.text == MARK + std::to_string(mine);
		(same ? equal : others)++;
		std::printf("%s  the world of %s is %s\n", same ? "ok  " : "FAIL", c.name.c_str(), same ? "equal to this one" : "different");
	};
	const on::Wire::Ears ears{
		[&](uint32_t line, std::string address) { std::printf("  %s calls.\n", address.c_str()); host.Connected(line, std::move(address), wire.Bond(line)); },
		[&](uint32_t line, const uint8_t *bytes, size_t count) { host.Received(line, bytes, count); },
		[&](uint32_t line, std::string why) { std::printf("  A line ended: %s\n", why.c_str()); host.Gone(line); }};
	while (true) {
		const double seconds = frames.Next();
		wire.Poll(ears);
		host.Update(seconds);
		const size_t guests = host.Guests();
		beacon.Update({host.Room().rules.name, VERSION, std::to_string(kilometres) + " km", int32_t(host.People().size()), host.Room().rules.most_players, !password.empty(), wire.Port(), ""});
		if (guests) played += seconds;
		if (frames.Tell(5)) {
			std::printf("step %llu, %zu guests, %d commands", static_cast<unsigned long long>(host.Now().tick), guests, commands);
			for (const on::Person &p : host.People()) if (!p.host) std::printf(", %s %d ms and %d steps behind", p.name.c_str(), p.delay, p.behind);
			std::printf("\n");
		}
		if (still < 0 && played > minutes * 60) {
			host.Look({on::Manage::What::Pause, 0, 1, "", {}});
			still = 0; mine = host.Now().Digest();
			on::Chat c; c.text = "stand still"; host.Say(c);
		}
		if (still >= 0 && ((still += seconds) > 30 || size_t(equal + others) >= std::max<size_t>(guests, 1))) break;
	}
	host.Close("The test is over.");
	const bool good = equal > 0 && others == 0;
	std::printf("%s  %d worlds equal, %d different, after %llu steps and %d commands\n", good ? "ok  " : "FAIL", equal, others, static_cast<unsigned long long>(host.Now().tick), commands);
	return good ? 0 : 1;
}

static int RunGuest(const std::string &address, const std::string &password)
{
	on::Wire wire;
	const uint32_t line = wire.Dial(address);
	Beside beside;
	Frames frames;
	Random random{uint32_t(std::chrono::steady_clock::now().time_since_epoch().count())}; // Only for what this player does, never for the world.
	int done = 0, refused = 0;
	double act = 0, still = 0;
	bool told = false, company = false;
	std::string said;
	on::Guest guest(VERSION, "Guest " + std::to_string(random.Below(900) + 100), [&](std::vector<uint8_t> b) { wire.Send(line, std::move(b)); }, Threads, beside.Give());
	if (!password.empty()) guest.Password(password);
	guest.on_done = [&](const Command &, const Result &r, uint32_t number) { if (number) (r.ok ? done : refused)++; };
	guest.on_refused = [&](uint32_t, const std::string &) { refused++; };
	guest.on_chat = [&](const on::Chat &c) { std::printf("  %s: %s\n", c.name.c_str(), c.text.c_str()); };
	const on::Wire::Ears ears{
		[&](uint32_t l, std::string who) { std::printf("  There is an answer from %s.\n", who.c_str()); guest.Bond(wire.Bond(l)); },
		[&](uint32_t, const uint8_t *bytes, size_t count) { guest.Received(bytes, count); },
		[&](uint32_t, std::string why) { std::printf("  %s\n", why.c_str()); guest.Gone(); }};
	while (guest.Stands() != on::Guest::State::Ended) {
		const double seconds = frames.Next();
		wire.Poll(ears);
		guest.Update(seconds);
		if (const std::string t = guest.Text(); t != said && guest.Stands() != on::Guest::State::Loading) { said = t; if (!t.empty()) std::printf("%s\n", t.c_str()); }
		if (guest.Stands() == on::Guest::State::NeedsPassword && password.empty()) { std::printf("Give it behind the address.\n"); return 2; }
		if (guest.Stands() != on::Guest::State::Playing) continue;
		const World &world = *guest.Now();
		if (frames.Tell(5)) std::printf("step %llu, %d commands done, %d refused\n", static_cast<unsigned long long>(world.tick), done, refused);
		if (guest.Room().paused) {
			/* All commands and steps before the pause have been told before the pause itself. */
			if (!told && (still += seconds) > 2) { told = true; on::Chat c; c.text = MARK + std::to_string(world.Digest()); guest.Say(c); }
			continue;
		}
		if ((act -= seconds) > 0) continue;
		act = 0.5;
		if (!company) { company = true; guest.Do({0, EconomyCommand{StartCompany{}}}); on::Chat c; c.text = "Hello from the other computer."; guest.Say(c); continue; }
		/* Short roads and tracks near the middle. Many are refused, which is a test too. */
		const int far = std::min(2000, int(world.Map()->Choices().width) * 400);
		Draft d;
		d.kind = random.Below(2) ? Kind::Track : Kind::Road;
		d.ax = (int(random.Below(uint32_t(2 * far))) - far) * 1000;
		d.ay = (int(random.Below(uint32_t(2 * far))) - far) * 1000;
		d.bx = d.ax + (int(random.Below(400)) - 200) * 1000;
		d.by = d.ay + (int(random.Below(400)) - 200) * 1000;
		guest.Do({0, Build{d}});
	}
	std::printf("%s\n%s  %d commands done, %d refused\n", guest.Text().c_str(), told ? "ok  " : "FAIL", done, refused);
	if (!guest.Report().empty()) std::printf("FAIL  %s\n", guest.Report().c_str());
	return told && guest.Report().empty() ? 0 : 1;
}

static int Find()
{
	on::Finder finder;
	Frames frames;
	double next = 0;
	while (frames.time < 4) {
		if (frames.time >= next) { finder.Look(); next += 1; }
		finder.Update(frames.Next());
	}
	for (const on::Notice &n : finder.Found()) std::printf("%-20s %s, %d of %d players%s\n    rv_together guest %s\n", n.name.c_str(), n.map.c_str(), n.players, n.most, n.password ? ", with a password" : "", n.address.c_str());
	if (finder.Found().empty()) std::printf("No game found. Is the other one open, and does its firewall let it through? Its address works too: rv_together guest 192.168.1.20\n");
	return finder.Found().empty() ? 1 : 0;
}

int main(int count, char **words)
{
	const std::string what = count > 1 ? words[1] : "";
	auto number = [&](int i, int standard) { return count > i ? std::atoi(words[i]) : standard; };
	if (what == "host") return RunHost(std::max(0.05, count > 2 ? std::atof(words[2]) : 5.0), SizeOf(number(3, 8)), uint16_t(std::clamp(number(4, on::PORT), 1, 65535)), count > 5 ? words[5] : "");
	if (what == "find") return Find();
	if (what == "guest" && count > 2) return RunGuest(words[2], count > 3 ? words[3] : "");
	std::printf("rv_together host [minutes] [kilometres] [port] [password]\nrv_together find\nrv_together guest ADDRESS [password]\n");
	return 2;
}
