// Riverfold: somebody on the way who damages, repeats, swaps, leaves out and cuts what goes over a line. And lines that break in the middle of a game.
#include "common.h"
#include "rv/multiplayer.h"
#include "rv/wire.h"
#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

namespace on = rv::online;
using Bytes = std::vector<uint8_t>;

static bool Until(const std::function<bool()> &good, double seconds = 20)
{
	for (const double end = Now() + seconds * 1000; Now() < end;) { if (good()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
	return good();
}
static double Work() { timespec t{}; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return double(t.tv_sec) * 1000 + double(t.tv_nsec) / 1e6; }

struct End {
	on::Wire wire;
	uint32_t line = 0;
	int came = 0, gone = 0;
	std::string why;
	secret::Key bond{};
	Bytes got;
	void Poll()
	{
		this->wire.Poll({[this](uint32_t l, std::string) { this->line = l; this->bond = this->wire.Bond(l); this->came++; }, [this](uint32_t, const uint8_t *b, size_t n) { this->got.insert(this->got.end(), b, b + n); },
			[this](uint32_t, std::string w) { this->gone++; this->why = std::move(w); }});
	}
};

/** Stands between a caller and a host, knows how their messages are cut, and does with them what it likes. */
class Middle {
public:
	/** What goes on in place of this message. @param host To the host. @param n 0: the message that makes the keys. */
	std::function<std::vector<Bytes>(bool host, int n, const Bytes &)> trick;
	bool drips = false;                    ///< Everything goes on in very small pieces.
	bool deaf = false;                     ///< Nothing goes on, but nobody is told, like a cable that is out.
	size_t holds = 0;                      ///< Nothing goes to the caller before so many bytes wait for it. Then all of them come at once.
	int cut_after = -1;                    ///< Bytes to the caller, after which both lines are cut.
	uint16_t port = 0;
	std::vector<Bytes> heard[2];           ///< All messages, to the caller and to the host.

	explicit Middle(uint16_t to) : to(to)
	{
		this->ear = ::socket(AF_INET, SOCK_STREAM, 0);
		sockaddr_in a = Home(0);
		if (::bind(this->ear, reinterpret_cast<sockaddr *>(&a), sizeof a) != 0 || ::listen(this->ear, 16) != 0) return;
		socklen_t size = sizeof a;
		::getsockname(this->ear, reinterpret_cast<sockaddr *>(&a), &size);
		this->port = ntohs(a.sin_port);
		::fcntl(this->ear, F_SETFL, O_NONBLOCK);
	}
	~Middle() { this->Cut(); ::close(this->ear); }
	std::string Address() const { return "127.0.0.1:" + std::to_string(this->port); }
	bool Open() const { return this->ends[0] >= 0; }
	void Cut() { for (int &e : this->ends) { if (e >= 0) ::close(e); e = -1; } }
	void Pump()
	{
		if (!this->Open()) {
			const int s = ::accept(this->ear, nullptr, nullptr);
			if (s < 0) return;
			this->ends[0] = s; this->ends[1] = ::socket(AF_INET, SOCK_STREAM, 0);
			sockaddr_in a = Home(this->to);
			if (::connect(this->ends[1], reinterpret_cast<sockaddr *>(&a), sizeof a) != 0) { this->Cut(); return; }
			for (int e : this->ends) { ::fcntl(e, F_SETFL, O_NONBLOCK); const int one = 1; ::setsockopt(e, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one); }
			for (int d = 0; d < 2; d++) { this->in[d].clear(); this->out[d].clear(); this->count[d] = -1; this->sent[d] = 0; this->heard[d].clear(); }
		}
		if (this->deaf) return;
		for (int d = 0; d < 2 && this->Open(); d++) { // d: to whom.
			uint8_t room[65536];
			for (int k = 0; k < 8 && this->out[d].size() < 1 << 20; k++) {
				const ssize_t n = ::recv(this->ends[1 - d], room, sizeof room, 0);
				if (n == 0) { this->over = true; break; }
				if (n < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK) this->over = true; break; }
				this->in[d].insert(this->in[d].end(), room, room + n);
			}
			this->Sort(d);
			if (d == 0 && this->sent[0] == 0 && this->out[0].size() < this->holds) continue;
			size_t n = std::min<size_t>(this->out[d].size(), this->drips ? 1 + size_t(this->sent[d]) % (this->sent[d] < 1500 ? 7 : 1999) : 65536);
			if (d == 0 && this->cut_after >= 0) n = std::min(n, size_t(std::max<int64_t>(0, this->cut_after - this->sent[0])));
			if (const ssize_t went = n ? ::send(this->ends[d], this->out[d].data(), n, MSG_NOSIGNAL) : 0; went > 0) { this->out[d].erase(this->out[d].begin(), this->out[d].begin() + went); this->sent[d] += went; }
			else if (went < 0 && errno != EAGAIN && errno != EWOULDBLOCK) this->over = true;
			if (d == 0 && this->cut_after >= 0 && this->sent[0] >= this->cut_after) this->over = true;
		}
		if (this->over) { this->Cut(); this->over = false; }
	}
	/** Says something of its own. */
	void Say(bool host, const Bytes &b) { this->out[host].insert(this->out[host].end(), b.begin(), b.end()); }
	static Bytes Framed(const Bytes &m) { Bytes b{uint8_t(m.size() >> 8), uint8_t(m.size())}; b.insert(b.end(), m.begin(), m.end()); return b; }

private:
	static sockaddr_in Home(uint16_t port) { sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); return a; }
	void Sort(int d)
	{
		Bytes &b = this->in[d];
		size_t at = 0;
		if (this->count[d] < 0) { if (b.size() < 4) return; this->Say(d, Bytes(b.begin(), b.begin() + 4)); at = 4; this->count[d] = 0; }
		while (b.size() - at >= 2) {
			const size_t n = size_t(b[at]) << 8 | b[at + 1];
			if (b.size() - at - 2 < n) break;
			const Bytes m(b.begin() + ptrdiff_t(at + 2), b.begin() + ptrdiff_t(at + 2 + n));
			at += n + 2;
			this->heard[d].push_back(m);
			const int number = this->count[d]++;
			for (const Bytes &x : this->trick ? this->trick(d, number, m) : std::vector<Bytes>{m}) this->Say(d, Framed(x));
		}
		b.erase(b.begin(), b.begin() + ptrdiff_t(at));
	}
	uint16_t to;
	int ear = -1, ends[2] = {-1, -1}, count[2] = {-1, -1};
	int64_t sent[2] = {0, 0};
	Bytes in[2], out[2];
	bool over = false;
};

/** Text of which each part is different. */
static Bytes Letter(size_t size, uint32_t seed) { Random r{seed}; Bytes b(size); for (uint8_t &x : b) x = uint8_t(r.Below(256)); return b; }

/** One line through a hand that does this. Whatever it does: what arrives is the begin of what was sent, and nothing else. */
static void Through(const std::string &name, bool ends, const std::function<std::vector<Bytes>(bool, int, const Bytes &)> &trick, const std::function<void(Middle &)> &more = {})
{
	End host, guest;
	host.wire.Listen(0, true);
	Middle m(host.wire.Port());
	m.trick = trick;
	if (more) more(m);
	guest.wire.Dial(m.Address(), host.wire.Mark());
	const Bytes to_host = Letter(150'000, 1), to_guest = Letter(250'000, 2);
	bool said_guest = false, said_host = false;
	auto all = [&] {
		m.Pump(); host.Poll(); guest.Poll();
		/* In many parts, so that there are many messages. */
		if (guest.came && !said_guest) { said_guest = true; for (size_t i = 0; i < to_host.size(); i += 10'000) guest.wire.Send(guest.line, Bytes(to_host.begin() + ptrdiff_t(i), to_host.begin() + ptrdiff_t(i + 10'000))); }
		if (host.came && !said_host) { said_host = true; for (size_t i = 0; i < to_guest.size(); i += 10'000) host.wire.Send(host.line, Bytes(to_guest.begin() + ptrdiff_t(i), to_guest.begin() + ptrdiff_t(i + 10'000))); }
		return ends ? guest.gone > 0 && (host.gone > 0 || !host.came) : host.got.size() >= to_host.size() && guest.got.size() >= to_guest.size();
	};
	const bool came = Until(all);
	for (int i = 0; i < 20; i++) all();
	auto begins = [](const Bytes &part, const Bytes &whole) { return part.size() <= whole.size() && std::equal(part.begin(), part.end(), whole.begin()); };
	const bool clean = begins(host.got, to_host) && begins(guest.got, to_guest);
	Check(came && clean && guest.gone <= 1 && host.gone <= 1, name + (ends ? ": the line ends, " + guest.why : ": all arrives"), double(host.got.size() + guest.got.size()));
}

static void TestMiddle()
{
	using All = std::vector<Bytes>;
	Through("only passing on", false, {});
	Through("in pieces of a few bytes", false, {}, [](Middle &m) { m.drips = true; });
	Through("the first answer together with much more", false, {}, [](Middle &m) { m.holds = 20'000; });
	int number = 0;
	for (int at : {0, 1, 3}) for (int where : {0, 40, 99999}) for (bool host : {false, true}) {
		Through("one bit changed, " + std::to_string(++number), true, [=](bool h, int n, const Bytes &b) { Bytes c = b; if (h == host && n == at) c[std::min(size_t(where), c.size() - 1)] ^= 4; return All{c}; });
	}
	for (bool host : {false, true}) {
		const std::string to = host ? " to the host" : " to the guest";
		Bytes kept;
		Through("one repeated" + to, true, [=](bool h, int n, const Bytes &b) { return h == host && n == 2 ? All{b, b} : All{b}; });
		Through("an old one again" + to, true, [=](bool h, int n, const Bytes &b) mutable { if (h == host && n == 1) kept = b; return h == host && n == 3 ? All{kept, b} : All{b}; });
		Through("two swapped" + to, true, [=](bool h, int n, const Bytes &b) mutable { if (h != host || (n != 2 && n != 3)) return All{b}; if (n == 2) { kept = b; return All{}; } return All{b, kept}; });
		Through("one left out" + to, true, [=](bool h, int n, const Bytes &b) { return h == host && n == 2 ? All{} : All{b}; });
		Through("a shorter one" + to, true, [=](bool h, int n, const Bytes &b) { return All{h == host && n == 2 ? Bytes(b.begin(), b.end() - 1) : b}; });
		Through("a longer one" + to, true, [=](bool h, int n, const Bytes &b) { Bytes c = b; if (h == host && n == 2) c.push_back(0); return All{c}; });
		Through("an empty one" + to, true, [=](bool h, int n, const Bytes &b) { return h == host && n == 2 ? All{Bytes{}, b} : All{b}; });
		Through("one cut in two" + to, true, [=](bool h, int n, const Bytes &b) { return h == host && n == 2 ? All{Bytes(b.begin(), b.begin() + ptrdiff_t(b.size() / 2)), Bytes(b.begin() + ptrdiff_t(b.size() / 2), b.end())} : All{b}; });
	}
	/* What one side says, back to itself: both ways have keys of their own. */
	Through("the words of the guest back to the guest", true, {}, [](Middle &m) { m.trick = [&m](bool h, int n, const Bytes &b) { if (h && n == 1) m.Say(false, Middle::Framed(b)); return All{b}; }; });
	/* Cut at any place: also in the middle of making the keys, and of a length. */
	Random r{4};
	for (int k = 0; k < 14; k++) { const int after = k < 8 ? k * 21 + 1 : int(r.Below(200'000)); Through("cut after " + std::to_string(after), true, {}, [=](Middle &m) { m.cut_after = after; }); }
}

/** Somebody who has written down a whole evening, and says it all to the host again. */
static void TestAgain()
{
	End host, guest, other;
	host.wire.Listen(0, true);
	Middle m(host.wire.Port());
	guest.wire.Dial(m.Address(), host.wire.Mark());
	Until([&] { m.Pump(); host.Poll(); guest.Poll(); return host.came && guest.came; });
	guest.wire.Send(guest.line, Letter(5000, 9));
	Check(Until([&] { m.Pump(); host.Poll(); return host.got.size() == 5000; }), "somebody writes everything down");
	const secret::Key bond = guest.wire.Bond(guest.line);
	Check(bond == host.wire.Bond(host.line) && bond != secret::Key{}, "with a bond of its own");
	const std::vector<Bytes> said = m.heard[1], answered = m.heard[0];
	m.Cut();
	Until([&] { host.Poll(); return host.gone == 1; });
	host.got.clear();
	/* A new line, on which the old words go. */
	m.trick = [&](bool h, int n, const Bytes &b) { return std::vector<Bytes>{h && size_t(n) < said.size() ? said[size_t(n)] : b}; };
	const int came = host.came;
	other.wire.Dial(m.Address());
	Until([&] { m.Pump(); host.Poll(); other.Poll(); return other.gone > 0; }, 5);
	for (size_t i = 1; i < said.size(); i++) m.Say(true, Middle::Framed(said[i]));
	Until([&] { m.Pump(); host.Poll(); return host.gone > 1; }, 3);
	Check(host.came == came + 1 && host.got.empty() && host.gone == 2, "the host hears nothing of it: " + host.why, double(host.got.size()));
	/* Nothing at all when the line was closed in the same look that saw it come. */
	Check(host.bond != bond, "and a proof of that evening does not fit");
	/* And the old answer of the host to a new guest. */
	End late;
	m.Cut();
	m.trick = [&](bool h, int n, const Bytes &b) { return std::vector<Bytes>{!h && size_t(n) < answered.size() ? answered[size_t(n)] : b}; };
	late.wire.Dial(m.Address(), host.wire.Mark());
	{ const bool good = Until([&] { m.Pump(); host.Poll(); late.Poll(); return late.gone > 0; }) && late.came == 0; Check(good, "an old answer is no answer: " + late.why); }
}

/** Invitations that are of another host, of an earlier evening, or of a computer that is not there. */
static void TestInvitation()
{
	auto host = std::make_unique<End>();
	End other;
	const secret::Key key = secret::RandomKey();
	host->wire.Own(key);
	host->wire.Listen(0, true); other.wire.Listen(0, true);
	const uint16_t port = host->wire.Port();
	const std::string at = "127.0.0.1:" + std::to_string(port), there = "127.0.0.1:" + std::to_string(other.wire.Port());
	auto call = [&](const std::string &word) {
		std::string address, mark;
		if (!on::ReadInvitation(word, address, mark)) return std::string("no invitation");
		End guest;
		guest.wire.Dial(address, mark);
		Until([&] { if (host) host->Poll(); other.Poll(); guest.Poll(); return guest.came || guest.gone; });
		return guest.came ? std::string("in") : guest.why;
	};
	const std::string word = on::Invitation(at, host->wire.Mark());
	Check(call(word) == "in", "an invitation works");
	Check(call(on::Invitation(there, host->wire.Mark())) == on::Wire::OTHER, "another host at that address is not the one of the invitation");
	host = std::make_unique<End>();
	{ const std::string why = call(word); Check(why != "in" && !why.empty(), "a host that is away: " + why); }
	host->wire.Own(key); host->wire.Listen(port, true);
	Check(host->wire.Port() == port && call(word) == "in", "the next evening, with the same key, it still works");
	host = std::make_unique<End>();
	host->wire.Listen(port, true);
	Check(call(word) == on::Wire::OTHER, "but not when that computer has got a new key");
}

/** Players around one host, each on a real line of their own. */
struct Evening {
	struct Player {
		std::unique_ptr<on::Wire> wire = std::make_unique<on::Wire>();
		std::unique_ptr<Middle> way;
		std::unique_ptr<on::Guest> guest;
		uint32_t line = 0;
		std::string why, name;
		int64_t bytes = 0;
	};
	std::unique_ptr<on::Wire> here = std::make_unique<on::Wire>();
	std::vector<std::thread> beside;
	on::Aside aside = [this](std::function<void()> w) { this->beside.emplace_back(std::move(w)); };
	std::unique_ptr<on::Host> host;
	std::vector<Player> players;
	int64_t sent = 0;

	explicit Evening(int size, int count)
	{
		MapChoices c;
		c.seed = 12; c.width = c.depth = size;
		NewGame g;
		g.map = MapPlan::Make(c, Threads);
		g.settings[Setting::Unlimited] = 1;
		this->here->Listen(0, true);
		this->host = std::make_unique<on::Host>(std::make_unique<World>(g, Threads), "1", "Joris", on::Host::Wires{[this](uint32_t l, Bytes b) { this->sent += int64_t(b.size()); this->here->Send(l, std::move(b)); }, [this](uint32_t l) { this->here->Close(l); }}, Threads, this->aside);
		this->host->Password("open sesame", 1000);
		this->players.resize(size_t(count));
		for (size_t i = 0; i < this->players.size(); i++) this->players[i].name = "Player " + std::to_string(i + 2);
	}
	~Evening() { this->players.clear(); this->host.reset(); for (std::thread &t : this->beside) t.join(); }
	void Call(Player &p, const secret::Key &own = secret::RandomKey())
	{
		p.guest.reset();
		p.line = p.wire->Dial(p.way ? p.way->Address() : "127.0.0.1:" + std::to_string(this->here->Port()), this->here->Mark());
		p.guest = std::make_unique<on::Guest>("1", p.name, [&p](Bytes b) { p.wire->Send(p.line, std::move(b)); }, Threads, this->aside, own, 1000);
		p.guest->Password("open sesame");
	}
	void Frame(double seconds = 0.002)
	{
		for (Player &p : this->players) if (p.way) p.way->Pump();
		this->here->Poll({[this](uint32_t l, std::string a) { this->host->Connected(l, a, this->here->Bond(l)); }, [this](uint32_t l, const uint8_t *b, size_t n) { this->host->Received(l, b, n); }, [this](uint32_t l, std::string) { this->host->Gone(l); }});
		for (Player &p : this->players) p.wire->Poll({[&p](uint32_t l, std::string) { if (l == p.line && p.guest) p.guest->Bond(p.wire->Bond(l)); }, [&p](uint32_t l, const uint8_t *b, size_t n) { p.bytes += int64_t(n); if (l == p.line && p.guest) p.guest->Received(b, n); }, [&p](uint32_t l, std::string w) { if (l == p.line) { p.why = w; if (p.guest) p.guest->Gone(); } }});
		this->host->Update(seconds);
		for (Player &p : this->players) if (p.guest) p.guest->Update(seconds);
	}
	bool Playing(const Player &p) const { return p.guest && p.guest->Stands() == on::Guest::State::Playing; }
	/** All stop at the same step and look at each other's worlds. */
	bool Same()
	{
		this->host->Look({on::Manage::What::Pause, 0, 1, "", {}});
		const bool still = Until([&] { this->Frame(); return std::all_of(this->players.begin(), this->players.end(), [&](const Player &p) { return !this->Playing(p) || (p.guest->Room().paused && p.guest->Now()->tick == this->host->Now().tick && p.guest->Hoped().empty()); }); });
		bool same = still;
		for (const Player &p : this->players) if (this->Playing(p)) same &= p.guest->Now()->Digest() == this->host->Now().Digest();
		this->host->Look({on::Manage::What::Pause, 0, 0, "", {}});
		return same;
	}
};

/** A guest whose line breaks: while the world comes, while building, and while the line is damaged. */
static void TestBack()
{
	Evening e(2, 2);
	Evening::Player &a = e.players[0], &b = e.players[1];
	a.way = std::make_unique<Middle>(e.here->Port());
	e.Call(b);
	{ const bool good = Until([&] { e.Frame(); return e.Playing(b); }, 60); Check(good, "somebody else plays along " + b.guest->Text()); }
	a.way->cut_after = 30'000;
	e.Call(a);
	{ const bool good = Until([&] { e.Frame(); return a.guest->Stands() == on::Guest::State::Ended; }, 60); Check(good, "a line that breaks while the world comes: " + a.guest->Text()); }
	a.way->cut_after = -1;
	e.Call(a, a.guest->Own());
	{ const bool good = Until([&] { e.Frame(); return e.Playing(a); }, 60); Check(good, "and the next time it works " + a.guest->Text()); }
	int done = 0;
	auto ear = [&] { a.guest->on_done = [&](const Command &, const Result &r, uint32_t mine) { done += mine && r.ok; }; };
	ear();
	a.guest->Do({0, EconomyCommand{StartCompany{}}});
	Until([&] { e.Frame(); return done > 0; });
	const uint8_t company = a.guest->Company();
	Check(done == 1 && company != 0, "with a company", company);
	/* Cut at any moment of coming in again: before, in and after the answer of the host. */
	int kept = 0;
	const secret::Key first = a.guest->Own();
	for (int k = 0; k < 24; k++) {
		a.way->Cut();
		Until([&] { e.Frame(); return a.guest->Stands() == on::Guest::State::Ended; });
		a.way->cut_after = 90 + k * 30;
		e.Call(a, first);
		Until([&] { e.Frame(); return a.guest->Stands() == on::Guest::State::Ended; });
		a.way->cut_after = -1;
		e.Call(a, first);
		Until([&] { e.Frame(); return e.Playing(a); });
		kept += a.guest->Company() == company;
	}
	Check(kept == 24, "a line that breaks at any moment of coming in: the company stays", kept);
	ear();
	/* Broken while it builds, some times, in two ways. */
	Random r{6};
	int back = 0;
	for (int k = 0; k < 6; k++) {
		for (int i = 0; i < 12; i++) { const double x = r.Below(1300) - 650.0, y = r.Below(1300) - 650.0; a.guest->Do(Line(i % 2 ? Kind::Track : Kind::Road, {x, y}, {x + 120, y + 40})); }
		const int frames = int(r.Below(12));
		for (int i = 0; i < frames; i++) e.Frame();
		if (k % 2) a.way->Cut();
		else a.way->trick = [](bool, int, const Bytes &m) { Bytes c = m; c.back() ^= 1; return std::vector<Bytes>{c}; };
		if (!Until([&] { e.Frame(); return a.guest->Stands() == on::Guest::State::Ended; })) break;
		a.way->trick = {};
		const secret::Key pass = a.guest->Own();
		e.Call(a, pass);
		ear();
		if (!Until([&] { e.Frame(); return e.Playing(a); }, 60)) { std::printf("      %s\n", a.guest->Text().c_str()); break; }
		back += a.guest->Company() == company;
	}
	Check(back == 6, "a line that breaks while building: each time back in the same company", back);
	/* A cable that is out: nobody hears that the line is gone. The player doesn't wait, but calls again over another way while the host still believes in the old line. */
	a.way->deaf = true;
	for (int i = 0; i < 50; i++) e.Frame();
	const secret::Key pass = a.guest->Own();
	const std::unique_ptr<Middle> old = std::move(a.way);
	e.Call(a, pass);
	{ const bool good = Until([&] { e.Frame(); return e.Playing(a); }, 60); Check(good && a.guest->Company() == company, "a dead line, and a new call before the host knows: " + a.guest->Text(), a.guest->Company()); }
	int here = 0;
	Until([&] { e.Frame(0.05); return false; }, 0.5);
	for (const auto &p : a.guest->Room().people) here += p.name == "Player 2";
	Check(here == 1, "and it is there once", here);
	/* The same without a call: after a while both of them know it. */
	a.way = std::make_unique<Middle>(e.here->Port());
	a.guest->Leave();
	Until([&] { e.Frame(); return a.guest->Stands() == on::Guest::State::Ended; }, 3);
	e.Call(a, pass);
	Until([&] { e.Frame(); return e.Playing(a); }, 60);
	a.way->deaf = true;
	{ const bool good = Until([&] { e.Frame(0.05); return a.guest->Stands() == on::Guest::State::Ended; }); Check(good, "a dead line ends by itself: " + a.guest->Text()); }
	a.way->Cut(); a.way->deaf = false;
	const secret::Key again = a.guest->Own();
	e.Call(a, again);
	{ const bool good = Until([&] { e.Frame(); return e.Playing(a); }, 60); Check(good && a.guest->Company() == company, "and afterwards the player is back " + a.guest->Text(), a.guest->Company()); }
	Check(e.Playing(b) && e.Same(), "all worlds are the same afterwards, also of who stayed");
	e.host->Close("Good night.");
	Until([&] { e.Frame(); return a.guest->Stands() == on::Guest::State::Ended; });
}

/** Eight players: what the lines cost. */
static void TestEight()
{
	Evening e(4, 7);
	for (Evening::Player &p : e.players) e.Call(p);
	const double begin = Now();
	{ const bool good = Until([&] { e.Frame(0.01); return std::all_of(e.players.begin(), e.players.end(), [&](const auto &p) { return e.Playing(p); }); }, 120); Check(good, "eight players, all in after ms", Now() - begin); }
	for (Evening::Player &p : e.players) p.guest->Do({0, EconomyCommand{StartCompany{}}});
	Until([&] { e.Frame(0.05); return std::all_of(e.players.begin(), e.players.end(), [&](const auto &p) { return p.guest->Company() != 0; }); });
	/* Half a minute of the game with much building, as fast as this computer can. */
	Random r{7};
	const int64_t sent = e.sent, tick = e.host->Now().tick;
	const double t = Now();
	int slow = 0;
	for (int i = 0; i < 600; i++) {
		Evening::Player &p = e.players[size_t(i) % e.players.size()];
		if (i % 3 == 0) { const double x = r.Below(3000) - 1500.0, y = r.Below(3000) - 1500.0; p.guest->Do(Line(i % 2 ? Kind::Track : Kind::Road, {x, y}, {x + 120, y + 40})); }
		const double f = Now();
		e.Frame(0.05);
		slow += Now() - f > 100;
	}
	const double steps = double(e.host->Now().tick - tick);
	std::printf("  %.0f steps in %.0f ms, %.0f bytes for each step from the host to all, %d slow frames\n", steps, Now() - t, double(e.sent - sent) / std::max(1.0, steps), slow);
	Check(e.Same(), "eight worlds, all the same");
	/* Only the lines: as many messages as eight players get in ten minutes. */
	End host;
	host.wire.Listen(0, true);
	std::vector<std::unique_ptr<End>> ends;
	std::vector<uint32_t> lines;
	for (int i = 0; i < 7; i++) { ends.push_back(std::make_unique<End>()); ends.back()->wire.Dial("127.0.0.1:" + std::to_string(host.wire.Port())); Until([&] { host.Poll(); ends.back()->Poll(); return ends.back()->came && host.came == i + 1; }); lines.push_back(host.line); }
	const int count = 12'000;
	const Bytes small = Letter(60, 3);
	const double w = Work();
	for (int i = 0; i < count; i++) { for (uint32_t l : lines) host.wire.Send(l, small); if (i % 200 == 0) for (auto &x : ends) x->Poll(); }
	Check(Until([&] { bool all = true; for (auto &x : ends) { x->Poll(); all &= x->got.size() == small.size() * count; } return all; }), "ten minutes of small messages for all");
	std::printf("  both ends of seven lines together: %.4f ms of work for a step\n", (Work() - w) / count);
	Check((Work() - w) / count < 0.5, "the lines cost next to nothing", (Work() - w) / count);
}

int main(int argc, char **argv)
{
	struct Part { const char *name; void (*run)(); } parts[] = {{"middle", TestMiddle}, {"again", TestAgain}, {"invitation", TestInvitation}, {"back", TestBack}, {"eight", TestEight}};
	for (const Part &p : parts) if (argc < 2 || !std::strcmp(argv[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
