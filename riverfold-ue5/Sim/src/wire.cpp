// Riverfold: lines between computers over TCP, and finding a game on the home network.
#include "rv/wire.h"
#include "rv/bridge.h"
#include "rv/cipher.h"
#include "rv/archive.h"
#include "rv/safe.h"
#include "sockets.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

namespace rv::online {
namespace {

/** How far a call has come. */
struct Called {
	enum class State : uint8_t { Waits, Answered, Failed } state = State::Waits;
	int error = 0;
	std::string codes;                     ///< What the system said, for who looks for a fault.
};
Called HowIsCall(Socket s)
{
	Called c;
	auto note = [&c](const char *what, long long value) { c.codes += (c.codes.empty() ? "" : ", ") + std::string(what) + " " + std::to_string(value); };
	bool ready = false, failed = false;
#ifdef _WIN32
	/* Microsoft documents select for this (connect, Remarks): a call that worked is in the second set, one that failed in the third.
	   WSAPoll tells about failed calls only since Windows 10 version 2004, and then with the same mark as for a call that worked. */
	fd_set write, except;
	FD_ZERO(&write); FD_ZERO(&except);
	FD_SET(s, &write); FD_SET(s, &except);
	timeval none{};
	const int n = ::select(0, nullptr, &write, &except, &none);
	if (n == 0) return c;
	if (n < 0) { c.error = Error(); note("select failed", c.error); c.state = Called::State::Failed; return c; }
	ready = FD_ISSET(s, &write) != 0; failed = FD_ISSET(s, &except) != 0;
	note("write", ready); note("except", failed);
	WSAPOLLFD p{};
	p.fd = s; p.events = POLLOUT;
	note("WSAPoll", WSAPoll(&p, 1, 0)); note("revents", p.revents);
#else
	pollfd p{};
	p.fd = s; p.events = POLLOUT;
	if (::poll(&p, 1, 0) <= 0) return c;
	ready = (p.revents & POLLOUT) != 0;
	failed = (p.revents & POLLNVAL) != 0;
	note("revents", p.revents);
#endif
	socklen_t size = sizeof c.error;
	getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&c.error), &size);
	note("SO_ERROR", c.error);
	sockaddr_storage other{}, own{};
	socklen_t a = sizeof other, b = sizeof own;
	const bool named = ::getpeername(s, reinterpret_cast<sockaddr *>(&other), &a) == 0;
	note("getpeername", named ? 0 : Error());
	bool linked = named;
#ifdef _WIN32
	/* All bits set: there is no connection, whatever the others say. */
	DWORD seconds = 0;
	int length = sizeof seconds;
	const bool asked = getsockopt(s, SOL_SOCKET, SO_CONNECT_TIME, reinterpret_cast<char *>(&seconds), &length) == 0;
	note("SO_CONNECT_TIME", asked ? (long long)(int32_t(seconds)) : -Error());
	linked &= asked && seconds != 0xFFFFFFFFu;
#endif
	/* A call to a closed port of this computer can, rarely, get that same port as its own, and then reaches itself. */
	const bool itself = named && ::getsockname(s, reinterpret_cast<sockaddr *>(&own), &b) == 0 && a == b && std::memcmp(&own, &other, size_t(a)) == 0;
	if (itself) note("reached itself", 1);
	c.state = ready && !failed && c.error == 0 && linked && !itself ? Called::State::Answered : Called::State::Failed;
	return c;
}

void Set(Socket s, int level, int name, int value) { setsockopt(s, level, name, reinterpret_cast<const char *>(&value), sizeof value); }

/** Who it is, without the port. An old address inside a new one is written the old way, so that a ban holds for both. */
std::string NameOf(const sockaddr_storage &a)
{
	char text[INET6_ADDRSTRLEN] = "";
	if (a.ss_family == AF_INET) inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in &>(a).sin_addr, text, sizeof text);
	else if (a.ss_family == AF_INET6) inet_ntop(AF_INET6, &reinterpret_cast<const sockaddr_in6 &>(a).sin6_addr, text, sizeof text);
	const std::string s = text;
	return s.starts_with("::ffff:") && s.find('.') != std::string::npos ? rv::Cut(s, 7) : s;
}

/** Gets lines ready to send and to hear. */
void Prepare(Socket s)
{
	NoWaiting(s);
	Set(s, IPPROTO_TCP, TCP_NODELAY, 1); // Steps are small, and may not wait for more.
	Set(s, SOL_SOCKET, SO_KEEPALIVE, 1);
#ifdef SO_NOSIGPIPE
	Set(s, SOL_SOCKET, SO_NOSIGPIPE, 1);
#endif
}

} // namespace

bool ReadAddress(const std::string &text, std::string &host, uint16_t &port)
{
	const size_t from = text.find_first_not_of(" \t\r\n"), to = text.find_last_not_of(" \t\r\n");
	if (from == std::string::npos) return false;
	const std::string s = rv::Cut(text, from, to - from + 1);
	std::string number;
	port = PORT;
	if (s[0] == '[') {
		const size_t end = s.find(']');
		if (end == std::string::npos || (end + 1 < s.size() && s[end + 1] != ':')) return false;
		host = rv::Cut(s, 1, end - 1);
		if (end + 1 < s.size()) { number = rv::Cut(s, end + 2); if (number.empty()) return false; }
	} else if (const size_t colon = s.find(':'); colon != std::string::npos && s.find(':', colon + 1) == std::string::npos) {
		host = s.substr(0, colon); number = rv::Cut(s, colon + 1);
		if (number.empty()) return false;
	} else host = s;
	if (host.empty() || host.size() > 253) return false;
	for (char c : host) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_' || c == ':' || c == '%')) return false;
	/* With more than one colon it is a new address, and has only these. */
	if (host.find(':') != std::string::npos && host.substr(0, host.find('%')).find_first_not_of("0123456789abcdefABCDEF:.") != std::string::npos) return false;
	if (!number.empty()) {
		if (number.size() > 5 || number.find_first_not_of("0123456789") != std::string::npos) return false;
		const int n = int(NumberIn(number));
		if (n < 1 || n > 65535) return false;
		port = uint16_t(n);
	}
	return true;
}

std::vector<std::string> Addresses(const std::string &text)
{
	std::vector<std::string> out;
	std::string host;
	uint16_t port = 0;
	for (size_t at = 0; at <= text.size();) {
		const size_t end = std::min(text.find(',', at), text.size());
		out.push_back(rv::Cut(text, at, end - at));
		if ((!ReadAddress(out.back(), host, port) && RelayOf(out.back()).empty()) || out.size() > 4) return {};
		at = end + 1;
	}
	return out;
}

bool AtHome(const std::string &address)
{
	if (address.find(',') != std::string::npos) { const auto all = Addresses(address); return !all.empty() && std::all_of(all.begin(), all.end(), [](const std::string &a) { return AtHome(a); }); }
	std::string host;
	uint16_t port = 0;
	if (!ReadAddress(address, host, port)) return false;
	in_addr four{};
	in6_addr six{};
	if (::inet_pton(AF_INET, host.c_str(), &four) == 1) return HomeNumber(ntohl(four.s_addr));
	if (::inet_pton(AF_INET6, host.substr(0, host.find('%')).c_str(), &six) == 1) {
		const uint8_t *b = reinterpret_cast<const uint8_t *>(&six);
		return (b[0] & 0xfe) == 0xfc || (b[0] == 0xfe && (b[1] & 0xc0) == 0x80) || host == "::1";
	}
	return host == "localhost" || host.ends_with(".local") || host.find('.') == std::string::npos;
}

/* An invitation, in letters of five bits: each address with what it is and its port when that is an unusual one, a password that the game made, the begin of the mark, and a sum against mistakes. */
static constexpr char LETTERS[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; // Without I, L, O and U, which look like others.
static constexpr size_t MARK_PART = 10, SUM_PART = 2;
enum : uint8_t { FOUR = 1, SIX = 2, NAMED = 3, WORD = 4, RELAYED = 5, HAS_PORT = 8 };

static int HexOf(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

std::string Invitation(const std::string &address, const std::string &mark, const std::string &password)
{
	const std::vector<std::string> all = Addresses(address);
	if (all.empty() || mark.size() < MARK_PART || password.size() > 100) return "";
	std::vector<uint8_t> b;
	auto add = [&](const void *p, size_t n) { b.insert(b.end(), static_cast<const uint8_t *>(p), static_cast<const uint8_t *>(p) + n); };
	for (const std::string &one : all) {
		std::string host;
		uint16_t port = 0;
		if (const std::string name = RelayOf(one); !name.empty()) { b.push_back(RELAYED); for (size_t i = 0; i < name.size(); i += 2) b.push_back(uint8_t(HexOf(name[i]) << 4 | HexOf(name[i + 1]))); continue; }
		ReadAddress(one, host, port);
		in_addr four{};
		in6_addr six{};
		const uint8_t with = port != PORT ? HAS_PORT : 0;
		if (::inet_pton(AF_INET, host.c_str(), &four) == 1) { b.push_back(FOUR | with); add(&four, 4); }
		else if (::inet_pton(AF_INET6, host.c_str(), &six) == 1) { b.push_back(SIX | with); add(&six, 16); }
		else if (host.find(':') != std::string::npos) return ""; // One with a % only means something on this computer.
		else { b.push_back(NAMED | with); b.push_back(uint8_t(host.size())); add(host.data(), host.size()); }
		if (with) { b.push_back(uint8_t(port >> 8)); b.push_back(uint8_t(port)); }
	}
	if (!password.empty()) { b.push_back(WORD); b.push_back(uint8_t(password.size())); add(password.data(), password.size()); }
	add(mark.data(), MARK_PART);
	const secret::Key sum = secret::Sha256(b.data(), b.size());
	add(sum.data(), SUM_PART);
	std::string out = "RF";
	uint32_t held = 0;
	int bits = 0, letters = 0;
	auto put = [&](uint32_t v) { if (letters++ % 4 == 0) out += '-'; out += LETTERS[v & 31]; };
	for (uint8_t x : b) { held = held << 8 | x; bits += 8; while (bits >= 5) { bits -= 5; put(held >> bits); } }
	if (bits) put(held << (5 - bits));
	return out;
}

/** Only the word itself. */
static bool ReadWord(const std::string &text, std::string &address, std::string &must, std::string *password)
{
	std::string s;
	for (char c : text) {
		if (c >= 'a' && c <= 'z') c = char(c - 32);
		if (c == ' ' || c == '-' || c == '\t' || c == '\r' || c == '\n') continue;
		s += c;
	}
	if (!s.starts_with("RF") || s.size() > 1000) return false;
	std::vector<uint8_t> b;
	uint32_t held = 0;
	int bits = 0;
	for (size_t i = 2; i < s.size(); i++) {
		const char c = s[i] == 'O' ? '0' : s[i] == 'I' || s[i] == 'L' ? '1' : s[i];
		const std::string_view all(LETTERS, 32);
		const size_t v = all.find(c);
		if (v == std::string_view::npos) return false;
		held = held << 5 | uint32_t(v); bits += 5;
		if (bits >= 8) { bits -= 8; b.push_back(uint8_t(held >> bits)); }
	}
	if (b.size() < 1 + MARK_PART + SUM_PART || bits >= 5 || (held & ((1u << bits) - 1))) return false;
	const secret::Key sum = secret::Sha256(b.data(), b.size() - SUM_PART);
	if (!std::equal(b.end() - ptrdiff_t(SUM_PART), b.end(), sum.begin())) return false;
	const size_t end = b.size() - SUM_PART - MARK_PART;
	std::string found, word;
	for (size_t at = 0; at < end;) {
		const uint8_t what = b[at] & 7;
		const size_t port = b[at] & HAS_PORT ? 2 : 0;
		if (b[at++] & ~(7 | HAS_PORT)) return false;
		const size_t size = what == FOUR ? 4 : what == SIX || what == RELAYED ? 16 : (what == NAMED || what == WORD) && at < end ? b[at++] : 0;
		if (!size || at + size + port > end) return false;
		if (what == WORD) { word.assign(b.begin() + ptrdiff_t(at), b.begin() + ptrdiff_t(at + size)); at += size + port; continue; }
		char name[INET6_ADDRSTRLEN] = "";
		std::string host;
		if (what == RELAYED) { host = "relay:"; for (size_t i = 0; i < size; i++) for (int k : {b[at + i] >> 4, b[at + i] & 15}) host += "0123456789abcdef"[k]; }
		else if (what == NAMED) host.assign(b.begin() + ptrdiff_t(at), b.begin() + ptrdiff_t(at + size));
		else { ::inet_ntop(what == FOUR ? AF_INET : AF_INET6, b.data() + at, name, sizeof name); host = name; }
		at += size;
		if (port) { host = (what == SIX ? "[" + host + "]" : host) + ":" + std::to_string(b[at] << 8 | b[at + 1]); at += 2; }
		found += (found.empty() ? "" : ", ") + host;
	}
	if (Addresses(found).empty() || !IsText(word)) return false;
	address = found;
	must.assign(b.begin() + ptrdiff_t(end), b.begin() + ptrdiff_t(end + MARK_PART));
	if (password) *password = word;
	return true;
}

bool ReadInvitation(const std::string &text, std::string &address, std::string &must, std::string *password)
{
	if (text.size() > 5000) return false;
	if (ReadWord(text, address, must, password)) return true;
	/* Somewhere in a whole message. */
	for (size_t at = text.find("RF"); at != std::string::npos; at = text.find("RF", at + 1))
		if (ReadWord(rv::Cut(text, at, text.find_first_not_of(std::string(LETTERS) + "-", at) - at), address, must, password)) return true;
	return false;
}

std::string OwnAddress(bool six)
{
	Begin();
	/* Choosing the other side of a UDP socket sends nothing. It only shows which way out this computer would take. The addresses are for examples (RFC 5737 and 3849). */
	const Socket s = ::socket(six ? AF_INET6 : AF_INET, SOCK_DGRAM, 0);
	if (s == NONE) return "";
	sockaddr_in to{};
	to.sin_family = AF_INET; to.sin_port = htons(9); to.sin_addr.s_addr = htonl(0xc0000201u);
	sockaddr_in6 there{};
	there.sin6_family = AF_INET6; there.sin6_port = htons(9);
	::inet_pton(AF_INET6, "2001:db8::1", &there.sin6_addr);
	sockaddr_storage own{};
	socklen_t size = sizeof own;
	const bool good = (six ? ::connect(s, reinterpret_cast<const sockaddr *>(&there), sizeof there) : ::connect(s, reinterpret_cast<const sockaddr *>(&to), sizeof to)) == 0 && ::getsockname(s, reinterpret_cast<sockaddr *>(&own), &size) == 0;
	Shut(s);
	return good ? NameOf(own) : "";
}

/* ---------------------------------------------------------------- Lines */

namespace {
constexpr uint8_t OPENING[] = {'R', 'F', 'L', '2'}; ///< Another way of talking gets another number.
constexpr size_t OPENING_SIZE = sizeof OPENING, PIECE = 32 * 1024, AT_ONCE = 512 * 1024;
constexpr size_t GREETINGS_EACH = 16;      ///< So many calls of one address may be making keys at the same time.
constexpr double GREETING = 10;            ///< Seconds for making the keys.
constexpr char BROKEN[] = "The line was disturbed. Join again.";
} // namespace

struct Wire::Works {
	struct Line {
		Socket socket = NONE;
		bool open = false;                 ///< Otherwise it is still calling.
		bool closing = false;
		double until = 0;                  ///< The end of calling, or of closing.
		std::deque<std::vector<uint8_t>> out;
		size_t at = 0, waiting = 0;
		std::vector<sockaddr_storage> others; ///< Further addresses of the same name.
		std::string why;                   ///< What the last address said.
		/* Under the veil: see cipher.h. */
		std::unique_ptr<secret::Veil> veil;
		bool called = false;               ///< This side is the host.
		std::string must;                  ///< How the mark of the host has to begin. Empty: any will do.
		std::string who;                   ///< The address, until the line is ready.
		std::vector<uint8_t> closed, came; ///< On its way out, and what came of a message that is not whole yet.
		size_t gone = 0;                   ///< So much of `closed` is out.
		bool Left() const { return !this->out.empty() || this->gone < this->closed.size(); }
		bool Speaks() const { return this->gone < this->closed.size() || (!this->out.empty() && this->veil && this->veil->Ready()); } ///< Has something that may go out now.
	};
	struct News { enum class What : uint8_t { Connected, Received, Gone } what; uint32_t line; std::string text; std::vector<uint8_t> bytes; };
	std::mutex lock;                       ///< For all below. The thread holds it only while it sends and fetches, never while it waits.
	std::map<uint32_t, Line> lines;
	std::deque<News> news;
	std::map<uint32_t, size_t> unread;
	Socket ear = NONE;
	uint32_t rounds = 0;                   ///< How often the thread has stopped waiting.
	std::condition_variable round;
	uint16_t port = 0;
	uint32_t next = 1;
	secret::Key own = secret::RandomKey(); ///< The lasting one. See Wire::Own.
	std::atomic<bool> stop{false};
	std::atomic<int> asking{0};            ///< Names that are being looked up.
	std::thread thread;
	bool telling = false;                  ///< See Wire::Tell.
	std::vector<std::string> steps;
	double since = 0;

	void Step(const std::string &text)
	{
		if (this->telling && this->steps.size() < 100) this->steps.push_back(std::to_string(int((Seconds() - this->since) * 1000)) + " ms: " + text);
	}
	void End(uint32_t id, const std::string &why)
	{
		auto l = this->lines.find(id);
		if (l == this->lines.end()) return;
		if (l->second.socket != NONE) Shut(l->second.socket);
		this->Step("line " + std::to_string(id) + " ends: " + why);
		const bool unheard = l->second.called && !l->second.veil->Ready(); // Nobody was told of it.
		if (!l->second.closing && !unheard) this->news.push_back({News::What::Gone, id, why, {}});
		this->lines.erase(l);
	}
	/** Calls the next address of this line. False: there is none. */
	bool Call(Line &l)
	{
		while (!l.others.empty()) {
			const sockaddr_storage a = l.others.front();
			l.others.erase(l.others.begin());
			const Socket s = ::socket(a.ss_family, SOCK_STREAM, 0);
			if (s == NONE) continue;
			Prepare(s);
			const int e = ::connect(s, reinterpret_cast<const sockaddr *>(&a), a.ss_family == AF_INET ? sizeof(sockaddr_in) : sizeof(sockaddr_in6)) == 0 ? 0 : Error();
			this->Step("connect to " + NameOf(a) + " gives " + std::to_string(e));
			if (e != 0 && !Later(e)) { l.why = Words(e); Shut(s); continue; }
			l.socket = s;
			l.until = Seconds() + (l.others.empty() ? 8 : 3);
			return true;
		}
		return false;
	}
	/** Not the computer that was meant. Perhaps it has another address; else the line ends. */
	void Other(uint32_t id, Line &l, const std::string &why)
	{
		if (l.called || l.closing || l.others.empty()) { this->End(id, why); return; }
		Shut(l.socket);
		l.socket = NONE; l.open = false; l.veil = nullptr; l.gone = 0;
		l.closed.clear(); l.came.clear();
		this->unread.erase(id);
		if (!this->Call(l)) this->End(id, why);
	}
	void Accept()
	{
		for (int i = 0; i < 16; i++) {
			sockaddr_storage a{};
			socklen_t size = sizeof a;
			const Socket s = ::accept(this->ear, reinterpret_cast<sockaddr *>(&a), &size);
			if (s == NONE) return;
			const std::string who = NameOf(a);
			size_t same = 0;
			for (auto &[id, l] : this->lines) same += l.called && l.who == who && !l.veil->Ready();
			if (this->lines.size() >= MOST_LINES || same >= GREETINGS_EACH) { Shut(s); continue; }
			Prepare(s);
			const uint32_t id = this->next++;
			Line &l = this->lines[id];
			l.socket = s;
			this->Greet(l, true, who);
		}
	}
	/** The line is there. Before anybody else hears of it, both ends make their keys. */
	void Greet(Line &l, bool called, std::string who)
	{
		l.open = true; l.called = called; l.who = std::move(who);
		l.until = Seconds() + GREETING;
		l.veil = std::make_unique<secret::Veil>(!called, called ? this->own : secret::Key{});
		if (called) return;
		l.closed.assign(OPENING, OPENING + OPENING_SIZE);
		Frame(l.closed, l.veil->Call());
	}
	static void Frame(std::vector<uint8_t> &out, const std::vector<uint8_t> &bytes)
	{
		out.push_back(uint8_t(bytes.size() >> 8)); out.push_back(uint8_t(bytes.size()));
		out.insert(out.end(), bytes.begin(), bytes.end());
	}
	/** Gives false when the line has ended. At most so much at once that the game never waits long for the lock. */
	bool Write(uint32_t id, Line &l)
	{
		for (size_t sent = 0; sent < AT_ONCE;) {
			if (l.gone == l.closed.size()) {
				l.closed.clear(); l.gone = 0;
				if (l.out.empty() || !l.veil->Ready()) return true;
				/* Many small ones go together, and a large one goes in pieces. */
				std::vector<uint8_t> text;
				while (!l.out.empty() && text.size() < PIECE) {
					const std::vector<uint8_t> &b = l.out.front();
					const size_t n = std::min(PIECE - text.size(), b.size() - l.at);
					text.insert(text.end(), b.begin() + ptrdiff_t(l.at), b.begin() + ptrdiff_t(l.at + n));
					l.at += n; l.waiting -= n;
					if (l.at == b.size()) { l.out.pop_front(); l.at = 0; }
				}
				const size_t whole = text.size() + secret::Veil::MARK;
				l.closed.push_back(uint8_t(whole >> 8)); l.closed.push_back(uint8_t(whole));
				l.veil->Close(text.data(), text.size(), l.closed);
			}
			const auto n = ::send(l.socket, reinterpret_cast<const char *>(l.closed.data() + l.gone), int(l.closed.size() - l.gone), QUIET);
			if (n < 0) { const int e = Error(); if (Later(e)) return true; this->End(id, Words(e)); return false; }
			l.gone += size_t(n); sent += size_t(n);
		}
		return true;
	}
	/** All whole messages that have come. False: the line has ended. */
	bool Open(uint32_t id, Line &l)
	{
		size_t at = 0;
		std::vector<uint8_t> text;
		auto whole = [&](std::vector<uint8_t> *message) {
			if (l.came.size() - at < 2) return size_t(0);
			const size_t n = size_t(l.came[at]) << 8 | l.came[at + 1];
			if (l.came.size() - at - 2 < n) return size_t(0);
			if (message) message->assign(l.came.begin() + ptrdiff_t(at + 2), l.came.begin() + ptrdiff_t(at + 2 + n));
			return n + 2;
		};
		if (!l.veil->Ready()) {
			/* Something that is no game of this version is seen at its first letters. */
			const size_t seen = std::min(l.came.size(), OPENING_SIZE);
			const char *other = "What answers there is no game of Riverfold, or one of another version.";
			if (std::memcmp(l.came.data(), OPENING, seen) != 0) { this->Other(id, l, other); return false; }
			if (seen < OPENING_SIZE) return true;
			at = OPENING_SIZE;
			std::vector<uint8_t> message, answer;
			const size_t size = whole(&message);
			/* Once it is whole, more may stand behind it: a host that has answered speaks at once. */
			if (!size && l.came.size() > 1000) { this->Other(id, l, other); return false; }
			if (!size) return true;
			at += size;
			if (l.called) {
				if (!l.veil->Answer(message, answer)) { this->End(id, BROKEN); return false; }
				l.closed.insert(l.closed.end(), OPENING, OPENING + OPENING_SIZE);
				Frame(l.closed, answer);
			} else {
				if (!l.veil->Hear(message)) { this->End(id, BROKEN); return false; }
				const secret::Key &k = l.veil->Host();
				const secret::Key mark = secret::Sha256(k.data(), k.size());
				if (l.must.size() > mark.size() || std::memcmp(mark.data(), l.must.data(), l.must.size()) != 0) { this->Other(id, l, Wire::OTHER); return false; }
			}
			this->news.push_back({News::What::Connected, id, l.who, {}});
		}
		while (const size_t size = whole(nullptr)) {
			if (!l.veil->Open(l.came.data() + at + 2, size - 2, text)) { this->End(id, BROKEN); return false; }
			at += size;
		}
		l.came.erase(l.came.begin(), l.came.begin() + ptrdiff_t(at));
		if (text.empty() || l.closing) return true;
		this->unread[id] += text.size();
		this->news.push_back({News::What::Received, id, "", std::move(text)});
		return true;
	}
	bool Read(uint32_t id, Line &l)
	{
		static thread_local std::vector<uint8_t> room(256 * 1024);
		for (size_t all = 0; this->unread[id] < MOST_UNREAD && all < AT_ONCE;) {
			const auto n = ::recv(l.socket, reinterpret_cast<char *>(room.data()), int(room.size()), 0);
			if (n < 0) { const int e = Error(); if (Later(e)) return true; this->End(id, Words(e)); return false; }
			if (n == 0) { this->End(id, "The other side closed the connection."); return false; }
			all += size_t(n);
			if (l.closing) continue; // Nobody listens any more.
			l.came.insert(l.came.end(), room.begin(), room.begin() + n);
			if (!this->Open(id, l)) return false;
		}
		return true;
	}
	void Run()
	{
		std::vector<Watched> list;
		std::vector<uint32_t> ids;
		double end = 0;
		while (true) {
			list.clear(); ids.clear();
			{
				const std::lock_guard hold(this->lock);
				if (this->stop) {
					/* What was sent last, such as a goodbye, still goes out. */
					if (end == 0) end = Seconds() + 1;
					bool left = false;
					for (auto &[id, l] : this->lines) left |= l.open && l.Speaks();
					if (!left || Seconds() > end) break;
				}
				if (this->ear != NONE) { Watched p{}; p.fd = this->ear; p.events = POLLIN; list.push_back(p); ids.push_back(0); }
				for (auto &[id, l] : this->lines) if (l.socket != NONE && l.open) {
					Watched p{};
					p.fd = l.socket;
					if (l.Speaks()) p.events |= POLLOUT;
					if (this->unread[id] < MOST_UNREAD) p.events |= POLLIN;
					if (p.events) { list.push_back(p); ids.push_back(id); } // Else it would wake for an end that nobody can hear yet.
				}
			}
			/* It wakes by itself after a moment, for what the game wants to send. */
			if (list.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(3));
			else Ask(list.data(), list.size(), 3);
			const std::lock_guard hold(this->lock);
			this->rounds++;
			this->round.notify_all();
			const double now = Seconds();
			for (size_t i = 0; i < list.size(); i++) {
				const auto got = list[i].revents;
				if (ids[i] == 0) { if (got && this->ear == list[i].fd) this->Accept(); continue; }
				auto found = this->lines.find(ids[i]);
				if (found == this->lines.end() || found->second.socket != list[i].fd) continue;
				Line &l = found->second;
				if (l.Speaks() && !this->Write(ids[i], l)) continue;
				if ((got & (POLLIN | POLLHUP | POLLERR)) && !this->Read(ids[i], l)) continue;
			}
			std::vector<uint32_t> over;
			for (auto &[id, l] : this->lines) if (!l.open && !l.closing && l.socket != NONE) {
				const Called c = HowIsCall(l.socket);
				if (!c.codes.empty()) this->Step("line " + std::to_string(id) + ": " + c.codes);
				if (c.state == Called::State::Answered) {
					sockaddr_storage a{};
					socklen_t length = sizeof a;
					::getpeername(l.socket, reinterpret_cast<sockaddr *>(&a), &length);
					this->Greet(l, false, NameOf(a));
				} else if (c.state == Called::State::Failed || now > l.until) {
					l.why = c.state == Called::State::Failed ? Words(c.error ? c.error : REFUSED) : "This computer does not answer.";
					Shut(l.socket); l.socket = NONE;
					if (!this->Call(l)) over.push_back(id);
				}
			}
			for (uint32_t id : over) this->End(id, std::string(this->lines[id].why));
			over.clear();
			for (auto &[id, l] : this->lines) if (l.open && !l.closing && !l.veil->Ready() && now > l.until) over.push_back(id);
			for (uint32_t id : over) this->Other(id, this->lines[id], "What answers there says nothing. It may be another program, or another version of the game.");
			over.clear();
			for (auto &[id, l] : this->lines) if (l.closing && (!l.Speaks() || now > l.until || !l.open)) over.push_back(id);
			for (uint32_t id : over) this->End(id, "");
		}
		const std::lock_guard hold(this->lock);
		for (auto &[id, l] : this->lines) if (l.socket != NONE) Shut(l.socket);
		this->lines.clear();
		if (this->ear != NONE) Shut(this->ear);
		this->ear = NONE;
	}
};

Wire::Wire() : works(std::make_shared<Works>())
{
	Begin();
	this->works->thread = std::thread([w = this->works.get()] { w->Run(); }); // throws: no, only when the computer has no room for one more thread, as with memory.
}

Wire::~Wire()
{
	this->works->stop = true;
	this->works->thread.join();
}

std::string Wire::Listen(uint16_t port, bool only_here)
{
	this->Deaf();
	int e = 0;
	/* One ear for old and new addresses. Where the new ones do not exist, only for old ones. */
	for (int family : {AF_INET6, AF_INET}) {
		if (only_here && family == AF_INET6) continue; // 127.0.0.1 is enough.
		const Socket s = ::socket(family, SOCK_STREAM, 0);
		if (s == NONE) { e = Error(); continue; }
#ifdef _WIN32
		Set(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
#else
		Set(s, SOL_SOCKET, SO_REUSEADDR, 1); // The port is free again right after a game ends.
#endif
		sockaddr_storage a{};
		socklen_t size;
		if (family == AF_INET6) { Set(s, IPPROTO_IPV6, IPV6_V6ONLY, 0); auto &six = reinterpret_cast<sockaddr_in6 &>(a); six.sin6_family = AF_INET6; six.sin6_port = htons(port); size = sizeof six; }
		else { auto &four = reinterpret_cast<sockaddr_in &>(a); four.sin_family = AF_INET; four.sin_port = htons(port); if (only_here) four.sin_addr.s_addr = htonl(INADDR_LOOPBACK); size = sizeof four; }
		if (::bind(s, reinterpret_cast<sockaddr *>(&a), size) != 0 || ::listen(s, 16) != 0) { e = Error(); Shut(s); continue; }
		NoWaiting(s);
		size = sizeof a;
		::getsockname(s, reinterpret_cast<sockaddr *>(&a), &size);
		const std::lock_guard hold(this->works->lock);
		this->works->ear = s;
		this->works->port = ntohs(family == AF_INET6 ? reinterpret_cast<sockaddr_in6 &>(a).sin6_port : reinterpret_cast<sockaddr_in &>(a).sin_port);
		return "";
	}
	return Words(e);
}

uint16_t Wire::Port() const { const std::lock_guard hold(this->works->lock); return this->works->port; }

void Wire::Deaf()
{
	Works &w = *this->works;
	std::unique_lock hold(w.lock);
	const Socket ear = w.ear;
	w.ear = NONE;
	w.port = 0;
	if (ear == NONE) return;
	/* While the thread still listens to it, the system goes on taking calls, that then nobody ever answers. It lets go within milliseconds. */
	const bool free = w.round.wait_for(hold, std::chrono::milliseconds(200), [&w, now = w.rounds] { return w.rounds != now; });
	Shut(ear);
	w.Step(std::string("stops listening, the thread had ") + (free ? "let go" : "NOT let go"));
}

void Wire::Tell()
{
	const std::lock_guard hold(this->works->lock);
	this->works->telling = true;
	this->works->since = Seconds();
	this->works->steps.clear();
}

std::vector<std::string> Wire::Steps() const { const std::lock_guard hold(this->works->lock); return this->works->steps; }

void Wire::Own(const secret::Key &key) { const std::lock_guard hold(this->works->lock); this->works->own = key; }
std::string Wire::Mark() const
{
	const std::lock_guard hold(this->works->lock);
	return MarkOf(secret::PublicOf(this->works->own));
}
std::string Wire::MarkOf(const secret::Key &open) { const secret::Key k = secret::Sha256(open.data(), open.size()); return {k.begin(), k.end()}; }

std::string Wire::MarkOf(uint32_t line) const
{
	const std::lock_guard hold(this->works->lock);
	auto l = this->works->lines.find(line);
	return l == this->works->lines.end() || !l->second.veil || !l->second.veil->Ready() ? "" : MarkOf(l->second.veil->Host());
}
secret::Key Wire::Bond(uint32_t line) const
{
	const std::lock_guard hold(this->works->lock);
	auto l = this->works->lines.find(line);
	return l == this->works->lines.end() || !l->second.veil || !l->second.veil->Ready() ? secret::Key{} : l->second.veil->Bond();
}

uint32_t Wire::Dial(const std::string &address, const std::string &must)
{
	const std::vector<std::string> ways = Addresses(address);
	uint32_t id;
	{
		const std::lock_guard hold(this->works->lock);
		id = this->works->next++;
		if (ways.empty()) { this->works->news.push_back({Works::News::What::Gone, id, "This is not an address. It looks like 192.168.1.20 or name.example:28470.", {}}); return id; }
		this->works->lines[id].must = must;
	}
	/* Looking up a name can take seconds. This may outlive the wire, and then does nothing. */
	std::thread([w = std::weak_ptr<Works>(this->works), id, ways] { // throws: no, only when the computer has no room for one more thread, as with memory.
		std::vector<sockaddr_storage> found;
		std::string host;
		int e = 0;
		for (const std::string &way : ways) {
			uint16_t port = 0;
			if (!ReadAddress(way, host, port)) continue; // "relay:" needs a Bridge.
			addrinfo want{}, *all = nullptr;
			want.ai_family = AF_UNSPEC; want.ai_socktype = SOCK_STREAM;
			e = ::getaddrinfo(host.c_str(), std::to_string(port).c_str(), &want, &all);
			if (e == 0) for (addrinfo *a = all; a && found.size() < 8; a = a->ai_next) if (a->ai_addrlen <= sizeof(sockaddr_storage) && (a->ai_family == AF_INET || a->ai_family == AF_INET6)) { sockaddr_storage s{}; std::memcpy(&s, a->ai_addr, size_t(a->ai_addrlen)); found.push_back(s); }
			if (all) ::freeaddrinfo(all);
		}
		const std::shared_ptr<Works> works = w.lock();
		if (!works || works->stop) return;
		const std::lock_guard hold(works->lock);
		auto l = works->lines.find(id);
		if (l == works->lines.end()) return;
		l->second.others = std::move(found);
		const bool known = !l->second.others.empty();
		works->Step("looking up " + host + " gives " + std::to_string(e) + ", addresses: " + std::to_string(l->second.others.size()));
		if (!works->Call(l->second)) works->End(id, known ? (l->second.why.empty() ? std::string("This computer cannot be reached.") : std::string(l->second.why)) : "There is no computer with the name " + host + ".");
	}).detach();
	return id;
}

void Wire::Send(uint32_t line, std::vector<uint8_t> bytes)
{
	const std::lock_guard hold(this->works->lock);
	auto l = this->works->lines.find(line);
	if (l == this->works->lines.end() || l->second.closing || bytes.empty()) return;
	l->second.waiting += bytes.size();
	l->second.out.push_back(std::move(bytes));
	if (l->second.waiting > MOST_WAITING) this->works->End(line, "The other side is too slow.");
}

void Wire::Close(uint32_t line)
{
	const std::lock_guard hold(this->works->lock);
	auto l = this->works->lines.find(line);
	if (l == this->works->lines.end() || l->second.closing) return;
	l->second.closing = true;
	l->second.until = Seconds() + 5;
}

void Wire::Poll(const Ears &ears)
{
	std::deque<Works::News> news;
	{
		const std::lock_guard hold(this->works->lock);
		news.swap(this->works->news);
		this->works->unread.clear();
	}
	/* Without the lock: whoever hears this may send and close. */
	for (Works::News &n : news) switch (n.what) {
		case Works::News::What::Connected: if (ears.connected) ears.connected(n.line, n.text); break;
		case Works::News::What::Received: if (ears.received) ears.received(n.line, n.bytes.data(), n.bytes.size()); break;
		case Works::News::What::Gone: if (ears.gone) ears.gone(n.line, n.text); break;
	}
}

/* ---------------------------------------------------------------- Finding a game at home */

namespace {
constexpr char CALL[] = "Riverfold? 1", REPLY[] = "Riverfold! 1";
constexpr size_t MOST_NOTICE = 600;

struct Card {
	Notice n;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.n.name, s.n.version, s.n.map, s.n.players, s.n.most, s.n.password, s.n.port); }
};

Socket Open(uint16_t port, int &e)
{
	Begin();
	const Socket s = ::socket(AF_INET, SOCK_DGRAM, 0);
	if (s == NONE) { e = Error(); return NONE; }
	NoWaiting(s);
	Set(s, SOL_SOCKET, SO_BROADCAST, 1);
	sockaddr_in a{};
	a.sin_family = AF_INET; a.sin_port = htons(port);
	if (::bind(s, reinterpret_cast<sockaddr *>(&a), sizeof a) != 0) { e = Error(); Shut(s); return NONE; }
	return s;
}

bool AtHome(const sockaddr_in &a) { return HomeNumber(ntohl(a.sin_addr.s_addr)); }
} // namespace

struct Beacon::Works { Socket socket = NONE; ~Works() { if (this->socket != NONE) Shut(this->socket); } };
Beacon::Beacon() : works(std::make_unique<Works>()) {}
Beacon::~Beacon() = default;

std::string Beacon::Begin(uint16_t port)
{
	this->works = std::make_unique<Works>();
	int e = 0;
	this->works->socket = Open(port, e);
	return this->works->socket == NONE ? Words(e) : "";
}

void Beacon::Update(const Notice &now)
{
	if (this->works->socket == NONE) return;
	std::vector<uint8_t> answer;
	for (int i = 0; i < 20; i++) {
		char bytes[64];
		sockaddr_in from{};
		socklen_t size = sizeof from;
		const auto n = ::recvfrom(this->works->socket, bytes, sizeof bytes, 0, reinterpret_cast<sockaddr *>(&from), &size);
		if (n < 0) { if (Later(Error())) return; continue; }
		if (size_t(n) != sizeof CALL || std::memcmp(bytes, CALL, sizeof CALL) != 0 || !AtHome(from)) continue;
		if (answer.empty()) {
			Card c{now};
			for (std::string *s : {&c.n.name, &c.n.version, &c.n.map}) if (s->size() > 120) s->resize(120);
			Saver s;
			s(c);
			answer.assign(REPLY, REPLY + sizeof REPLY);
			answer.insert(answer.end(), s.bytes.begin(), s.bytes.end());
		}
		::sendto(this->works->socket, reinterpret_cast<const char *>(answer.data()), int(answer.size()), QUIET, reinterpret_cast<sockaddr *>(&from), size);
	}
}

struct Finder::Works { Socket socket = NONE; ~Works() { if (this->socket != NONE) Shut(this->socket); } };
Finder::Finder() : works(std::make_unique<Works>()) {}
Finder::~Finder() = default;

void Finder::Look(uint16_t port)
{
	int e = 0;
	if (this->works->socket == NONE) this->works->socket = Open(0, e);
	if (this->works->socket == NONE) return;
	/* To everybody at home, and to this computer, which does not always hear its own call. */
	for (uint32_t to : {0xffffffffu, 0x7f000001u}) {
		sockaddr_in a{};
		a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(to);
		::sendto(this->works->socket, CALL, int(sizeof CALL), QUIET, reinterpret_cast<sockaddr *>(&a), sizeof a);
	}
}

bool Finder::Update(double seconds)
{
	bool changed = false;
	for (auto &[address, old] : this->age) old += seconds;
	if (this->works->socket != NONE) for (int i = 0; i < 100; i++) {
		uint8_t bytes[MOST_NOTICE];
		sockaddr_storage from{};
		socklen_t size = sizeof from;
		const auto n = ::recvfrom(this->works->socket, reinterpret_cast<char *>(bytes), sizeof bytes, 0, reinterpret_cast<sockaddr *>(&from), &size);
		if (n < 0) { if (Later(Error())) break; continue; }
		if (size_t(n) <= sizeof REPLY || std::memcmp(bytes, REPLY, sizeof REPLY) != 0) continue;
		const std::vector<uint8_t> inside(bytes + sizeof REPLY, bytes + n);
		Loader l(inside);
		l.longest = 200;
		l.strict = true;
		Card c;
		l(c);
		if (!l.Good() || !l.AtEnd() || !c.n.port || c.n.players < 0 || c.n.most < 1 || c.n.most > 255 || c.n.players > c.n.most) continue;
		c.n.address = NameOf(from) + ":" + std::to_string(c.n.port);
		this->age[c.n.address] = 0;
		auto old = std::find_if(this->found.begin(), this->found.end(), [&](const Notice &o) { return o.address == c.n.address; });
		if (old != this->found.end() && *old == c.n) continue;
		if (old != this->found.end()) *old = c.n; else if (this->found.size() < 200) this->found.push_back(c.n);
		changed = true;
	}
	changed |= std::erase_if(this->found, [&](const Notice &n) { return this->age[n.address] > 7; }) > 0;
	std::erase_if(this->age, [](const auto &a) { return a.second > 7; });
	if (changed) std::sort(this->found.begin(), this->found.end(), [](const Notice &a, const Notice &b) { return a.name != b.name ? a.name < b.name : a.address < b.address; });
	return changed;
}

} // namespace rv::online
