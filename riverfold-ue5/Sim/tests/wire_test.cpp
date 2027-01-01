// Riverfold: real lines, inside one computer. See Docs/connection.md.
#include "common.h"
#include "rv/cipher.h"
#include "rv/multiplayer.h"
#include "rv/wire.h"
#include "pretend_service.h"

#ifndef _WIN32
#	include <netinet/in.h>
#	include <sys/socket.h>
#	include <unistd.h>
#endif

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

/** An invitation with more than one address, and a password that the friend needn't type. */
static void TestWays()
{
	const std::string mark(32, 'm'), two = "84.17.5.7, [2a02:a450:1:2::3]:28471";
	std::string at, must, word;
	const std::string one = on::Invitation(two, mark, "k3f9x2ab");
	Check(on::ReadInvitation("Play with me: " + one + "\nTonight?", at, must, &word) && at == two && word == "k3f9x2ab" && mark.starts_with(must), "two addresses and a password, inside a message: " + one);
	Check(on::ReadInvitation(on::Invitation("84.17.5.7", mark), at, must, &word) && at == "84.17.5.7" && word.empty(), "without a password there is none");
	Check(on::Addresses(two).size() == 2 && on::Addresses("a b, c").empty() && on::Addresses("").empty() && on::Addresses("1.1.1.1,2.2.2.2,3.3.3.3,4.4.4.4,5.5.5.5").empty(), "lists of addresses");
	Check(on::AtHome("192.168.1.2, 10.0.0.1") && !on::AtHome("192.168.1.2, 84.17.5.7"), "at home only when all are");
	int taken = 0;
	for (size_t i = 3; i < one.size(); i++) for (char c : {'0', '7', 'K', 'Z'}) { std::string w = one; if (w[i] == c || w[i] == '-') continue; w[i] = c; taken += on::ReadInvitation(w, at, must); }
	Check(taken <= 1, "a wrong letter is seen", taken);

	/* The first one doesn't answer, and behind the second another computer does. */
	Here a, other, b;
	a.wire.Listen(0); other.wire.Listen(0);
	const std::string host = "127.0.0.1:", last = host + std::to_string(a.wire.Port());
	b.wire.Dial(host + "9, " + last, a.wire.Mark());
	Check(Until([&] { a.Poll(); b.Poll(); return !b.lines.empty() || b.gone; }) && b.lines.size() == 1 && !b.gone, "the next address is tried: " + b.why);
	b.lines.clear();
	b.wire.Dial(host + std::to_string(other.wire.Port()) + ", " + last, a.wire.Mark());
	Check(Until([&] { a.Poll(); other.Poll(); b.Poll(); return !b.lines.empty() || b.gone; }) && b.lines.size() == 1 && !b.gone, "also when another computer answers at the first: " + b.why);
	b.wire.Dial(host + std::to_string(other.wire.Port()) + ", " + host + "9", a.wire.Mark());
	Check(Until([&] { other.Poll(); b.Poll(); return b.gone > 0; }) && b.lines.size() == 1, "and that is all: " + b.why);
	b.lines.clear(); b.gone = 0;
	b.wire.Dial(host + "9, " + host + "10", a.wire.Mark());
	Check(Until([&] { b.Poll(); return b.gone > 0; }) && b.gone == 1 && b.lines.empty(), "none of them: " + b.why);
}

/** Somebody who can only be reached through a service. */
static void TestBridge()
{
	pretend::Post post;
	const std::string anna(32, 'a'), bob(32, 'b'), cleo = "0123456789abcdef0123456789abcdef";
	on::Bridge at_anna(std::make_unique<pretend::Friend>(post, anna)), at_bob(std::make_unique<pretend::Friend>(post, bob)), at_cleo(std::make_unique<pretend::Friend>(post, cleo));
	Check(at_anna.Own().empty(), "nobody is known to the service before it is asked");
	for (on::Bridge *b : {&at_anna, &at_bob, &at_cleo}) b->Begin();
	std::string at, must;
	const std::string word = on::Invitation("84.17.5.7, " + at_cleo.Own(), std::string(32, 'm'));
	Check(on::ReadInvitation(word, at, must) && at == "84.17.5.7, relay:" + cleo && on::RelayOf("relay:" + cleo) == cleo && on::RelayOf("relay:12").empty() && on::RelayOf("84.17.5.7").empty(), "a name in the service stands in an invitation: " + word);
	Check(!on::AtHome("relay:" + cleo) && on::Invitation("relay:" + cleo, std::string(32, 'm')).size() > 20, "and is not at home");

	Here a, b, c;
	a.wire.Listen(0);
	auto poll = [&] { a.Poll(); b.Poll(); c.Poll(); at_anna.Update(); at_bob.Update(); at_cleo.Update(); };
	b.wire.Dial("127.0.0.1:9, " + at_bob.Reach(anna), a.wire.Mark());
	Check(Until([&] { poll(); return b.gone > 0; }) && b.lines.empty(), "as long as the game is closed nobody comes in: " + b.why);
	b.gone = 0;
	at_anna.Host(a.wire.Port());
	const uint32_t line = b.wire.Dial("127.0.0.1:9, relay:" + anna + ", " + at_bob.Reach(anna), a.wire.Mark());
	Check(Until([&] { poll(); return a.lines.size() == 1 && b.lines.size() == 1; }) && b.wire.Bond(line) == a.wire.Bond(a.lines[0]), "then somebody comes in, encrypted from end to end, " + a.address);
	const std::string bobs = a.address;
	c.wire.Dial(at_cleo.Reach(anna), a.wire.Mark());
	Check(Until([&] { poll(); return a.lines.size() == 2 && c.lines.size() == 1; }) && a.address != bobs && a.address.starts_with("127.") && bobs.starts_with("127."), "another player has another address, " + a.address);

	Bytes much(6'000'000), back(900'000);
	for (size_t i = 0; i < much.size(); i++) much[i] = uint8_t(i * 2654435761u >> 24);
	for (size_t i = 0; i < back.size(); i++) back[i] = uint8_t(i * 40503u >> 8);
	const double t = Now();
	a.wire.Send(a.lines[0], much); a.wire.Send(a.lines[1], back); b.wire.Send(line, back);
	Check(Until([&] { poll(); return b.got.size() >= much.size() && c.got.size() >= back.size() && a.got.size() >= back.size(); }, 40) && b.got == much && c.got == back && a.got == back, "much at once, to both and back, ms", Now() - t);
	Check(post.largest <= on::Bridge::PACKET, "in small packets", double(post.largest));

	b.got.clear();
	a.wire.Send(a.lines[0], Bytes(500'000, 7));
	a.wire.Close(a.lines[0]);
	Check(Until([&] { poll(); return b.gone > 0; }) && b.got.size() == 500'000, "the last words arrive", double(b.got.size()));
	b.lines.clear(); b.gone = 0;
	b.wire.Dial(at_bob.Reach(anna), a.wire.Mark());
	Check(Until([&] { poll(); return b.lines.size() == 1; }) && a.address == bobs, "coming back, with the same address");
	b.wire.Dial(at_bob.Reach(std::string(32, 'd')), a.wire.Mark());
	Check(Until([&] { poll(); return b.gone > 0; }, 5), "nobody has that name: " + b.why);
	Check(at_bob.Reach(anna).size() > 10 && post.forgotten == 0, "who still talks is not forgotten");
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

/* ---------------------------------------------------------------- Under the veil */

static Bytes Hex(std::string_view s) { Bytes b; auto n = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }; for (size_t i = 0; i + 1 < s.size(); i += 2) b.push_back(uint8_t(n(s[i]) << 4 | n(s[i + 1]))); return b; }
static secret::Key KeyOf(std::string_view s) { const Bytes b = Hex(s); secret::Key k{}; std::copy(b.begin(), b.end(), k.begin()); return k; }
static std::string Letters(const Bytes &b) { return {b.begin(), b.end()}; }

/** Published numbers of Noise_NX_25519_ChaChaPoly_SHA256: cacophony 0.10.1, vectors/cacophony.txt (public domain). */
static void TestVeil()
{
	const std::string about = Letters(Hex("4a6f686e2047616c74"));
	const secret::Key own = KeyOf("4a3acbfdb163dec651dfa3194dece676d437029c62a408b4c5ea9114246e4893");
	secret::Veil caller(true, {}, KeyOf("893e28b9dc6ca8d611ab664754b8ceb7bac5117349a4439a6b0569da977c464a"), about), called(false, own, KeyOf("bbdb4cdbd309f1a1f2e1456967fe288cadd6f712d65dc7b7793d5e63da6b375b"), about);
	static const char *const SAID[][2] = {
		{"4c756477696720766f6e204d69736573", "ca35def5ae56cec33dc2036731ab14896bc4c75dbb07a61f879f8e3afa4c79444c756477696720766f6e204d69736573"},
		{"4d757272617920526f746862617264", "95ebc60d2b1fa672c1f46a8aa265ef51bfe38e7ccb39ec5be34069f1448088430da8899553a0e2d18bb3bcdf632634e25dd60e400ecc50c371de2cd83257c7636c5913e463b6bd3f3efe3eb1c9e92f10dde5d45c312e42ff98cfadd9f9e92b01ec7604e5d2150eef5db0aed53ab203"},
		{"462e20412e20486179656b", "deefd230bea16077f1ceecaad5e4284c3bf2c564e20f694a61b9d4"},
		{"4361726c204d656e676572", "6bfa60de93cf432f460dcc86cf66716c22ffb502125832433808c0"},
		{"4a65616e2d426170746973746520536179", "9c9608d8fc3ef689ae393775e8bb60c16f28ab12ff5c94015961e54addb3d64983"},
		{"457567656e2042f6686d20766f6e2042617765726b", "2490983755cc8a904f08a5876acb67db6821de003421b2f72f9f2389b21105ed4d43c4c799"},
	};
	Bytes answer;
	std::string text;
	const Bytes call = caller.Call(Letters(Hex(SAID[0][0])));
	Check(call == Hex(SAID[0][1]), "the first message is the published one");
	Check(called.Answer(call, answer, Letters(Hex(SAID[1][0]))) && answer == Hex(SAID[1][1]), "the second one too");
	Check(caller.Hear(answer, &text) && text == Letters(Hex(SAID[1][0])) && caller.Host() == secret::PublicOf(own), "who calls hears the text, and the mark of the host");
	Check(caller.Bond() == called.Bond() && caller.Bond() == KeyOf("6959d38aed4b70824a50c722b47c07e00e88eb3eb14f351c11cbee4f56dac33b"), "both have the published bond");
	for (size_t i = 2; i < std::size(SAID); i++) {
		secret::Veil &from = i % 2 ? called : caller, &to = i % 2 ? caller : called;
		const Bytes plain = Hex(SAID[i][0]);
		Bytes closed, open;
		from.Close(plain.data(), plain.size(), closed);
		Check(closed == Hex(SAID[i][1]) && to.Open(closed.data(), closed.size(), open) && open == plain, "message as published", double(i));
	}
	/* Changed, repeated, left out, and points that would give everybody the same key. */
	Bytes a, b, open;
	const Bytes word{1, 2, 3};
	caller.Close(word.data(), 3, a);
	caller.Close(word.data(), 3, b);
	Bytes wrong = a;
	wrong[1] ^= 1;
	Check(a != b && !called.Open(wrong.data(), wrong.size(), open) && !called.Open(b.data(), b.size(), open) && open.empty(), "a changed message and one that is too early are refused");
	Check(called.Open(a.data(), a.size(), open) && !called.Open(a.data(), a.size(), open) && called.Open(b.data(), b.size(), open), "the right one is taken, but only once");
	secret::Veil weak(false, own);
	Check(!weak.Answer(Bytes(32, 0), answer) && !weak.Ready(), "a key that is no key is refused");
}

/** Somebody between the two, who gives each of them a line of their own. */
static void TestBetween()
{
	Here host, middle, guest;
	host.wire.Listen(0); middle.wire.Listen(0);
	const std::string there = "127.0.0.1:" + std::to_string(host.wire.Port()), false_one = "127.0.0.1:" + std::to_string(middle.wire.Port());
	auto all = [&] { host.Poll(); middle.Poll(); guest.Poll(); };
	const uint32_t good = guest.wire.Dial(there, host.wire.Mark());
	Check(Until([&] { all(); return !host.lines.empty() && !guest.lines.empty(); }) && guest.wire.MarkOf(good) == host.wire.Mark(), "the host shows its mark");
	const secret::Key bond = guest.wire.Bond(good);
	Check(bond == host.wire.Bond(host.lines[0]) && bond != secret::Key{}, "both ends have the same bond");
	guest.lines.clear();
	guest.wire.Dial(false_one, host.wire.Mark());
	Check(Until([&] { all(); return guest.gone == 1; }) && guest.lines.empty() && guest.why == on::Wire::OTHER, guest.why);
	const uint32_t loose = guest.wire.Dial(false_one);
	Check(Until([&] { all(); return !guest.lines.empty(); }) && guest.wire.Bond(loose) != bond, "without a mark somebody else can answer, with another bond");
	/* So a proof of the password for that line opens nothing on another one. */
	const secret::Lock lock = secret::LockFor("open sesame", 1000);
	const secret::Question q = secret::Ask(lock);
	const secret::Proof p = secret::Prove("open sesame", q, on::Bound("game", guest.wire.Bond(loose)));
	Check(!secret::Opens(lock, q, p, on::Bound("game", bond)) && secret::Opens(lock, q, p, on::Bound("game", guest.wire.Bond(loose))), "and a password that it overhears is of no use");
	/* A host with a kept key is the same one the next evening. */
	on::Wire one, two;
	const secret::Key key = secret::RandomKey();
	one.Own(key); two.Own(key);
	Check(one.Mark() == two.Mark() && one.Mark() != host.wire.Mark(), "a kept key gives the same mark");
}

static void TestInvitations()
{
	on::Wire wire;
	const std::string mark = wire.Mark();
	std::string at, must;
	for (const char *a : {"192.168.1.20", "203.0.113.7:28999", "2001:db8::17", "[2001:db8::17]:99", "house.example", "a-long-name.of-a-house.example:1025"}) {
		std::string word = on::Invitation(a, mark), low;
		const bool good = on::ReadInvitation(word, at, must) && at == a && mark.starts_with(must) && must.size() == 10;
		Check(good, std::string(a) + " is " + word);
		for (char c : word) low += c == '-' ? ' ' : c >= 'A' && c <= 'Z' ? char(c + 32) : c;
		Check(on::ReadInvitation(" " + low + "\n", at, must) && at == a, "and may be typed in small letters");
	}
	const std::string word = on::Invitation("192.168.1.20", mark);
	int taken = 0;
	for (size_t i = 0; i < word.size(); i++) for (char c : {'0', '7', 'K', 'Z'}) { std::string w = word; if (w[i] == c || w[i] == '-') continue; w[i] = c; taken += on::ReadInvitation(w, at, must); }
	Check(taken <= 1, "a wrong letter is noticed", taken); // One in 65,536 slips through.
	int nonsense = 0;
	Random r{11};
	for (int i = 0; i < 20000; i++) { std::string w = "RF"; for (int k = r.Below(60); k > 0; k--) w += "0123456789ABCDEFGHJKMNPQRSTVWXYZ-ilou"[r.Below(37)]; nonsense += on::ReadInvitation(w, at, must); }
	Check(nonsense <= 3 && !on::ReadInvitation("", at, must) && !on::ReadInvitation("RF", at, must) && !on::ReadInvitation("192.168.1.20", at, must), "nonsense is refused", nonsense);
	Check(on::Invitation("a b", mark).empty() && on::Invitation("fe80::1%eth0", mark).empty(), "no invitation to an address that is none");
	Check(on::AtHome("192.168.1.20:80") && on::AtHome("::1") && on::AtHome("fe80::1") && !on::AtHome("203.0.113.7") && !on::AtHome("house.example"), "which addresses are at home");
}

#ifndef _WIN32
/** Programs that speak another language, or say nothing. */
static void TestStrangers()
{
	Here host;
	host.wire.Listen(0);
	Random r{5};
	int through = 0;
	std::vector<int> open;
	for (int i = 0; i < 60; i++) {
		const int raw = ::socket(AF_INET, SOCK_STREAM, 0);
		sockaddr_in to{};
		to.sin_family = AF_INET; to.sin_port = htons(host.wire.Port()); to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		if (::connect(raw, reinterpret_cast<const sockaddr *>(&to), sizeof to) != 0) { ::close(raw); continue; }
		Bytes b;
		if (i % 3) b = {'R', 'F', 'L', '2'};
		for (int k = r.Below(200); k > 0; k--) b.push_back(uint8_t(r.Below(256)));
		if (!b.empty()) through += ::send(raw, b.data(), b.size(), MSG_NOSIGNAL) > 0;
		if (i % 6) ::close(raw); else open.push_back(raw);
		host.Poll();
	}
	std::this_thread::sleep_for(std::chrono::milliseconds(200));
	host.Poll();
	Check(host.got.empty(), "nothing of it is heard, calls", double(through));
	Here guest;
	guest.wire.Dial("127.0.0.1:" + std::to_string(host.wire.Port()));
	host.lines.clear();
	Check(Until([&] { host.Poll(); guest.Poll(); return !guest.lines.empty(); }), "and afterwards a real guest still comes in");
	for (int s : open) ::close(s);
}
#endif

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
			here.Poll({[&](uint32_t l, std::string a) { host.Connected(l, a, here.Bond(l)); }, [&](uint32_t l, const uint8_t *b, size_t n) { host.Received(l, b, n); }, [&](uint32_t l, std::string) { host.Gone(l); }});
			there.Poll({[&](uint32_t l, std::string) { guest.Bond(there.Bond(l)); }, [&](uint32_t, const uint8_t *b, size_t n) { guest.Received(b, n); }, [&](uint32_t, std::string) { guest.Gone(); }});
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
	TestVeil();
	TestInvitations();
	TestWays();
	TestBridge();
	TestBetween();
#ifndef _WIN32
	TestStrangers();
#endif
	TestLines();
	TestFinding();
	TestGame();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
