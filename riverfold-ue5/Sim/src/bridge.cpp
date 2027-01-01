// Riverfold: a line through a service that brings packets.
#include "rv/bridge.h"
#include "rv/secret.h"
#include "sockets.h"
#include <algorithm>
#include <list>
#include <map>
#include <vector>

namespace rv::online {

/* A packet: what it is, the number of the line (four bytes, chosen by who calls), and bytes of the line. */
enum : uint8_t { KNOCK = 1, OPEN = 2, DATA = 3, CLOSE = 4, FROM_CALLER = 0x80 };
static constexpr size_t HEAD = 5, MOST_KEPT = 64 * 1024 * 1024;
static constexpr int MOST_LINES = 64, LINES_EACH = 4, PACKETS_AT_ONCE = 400;

std::string RelayOf(const std::string &address)
{
	const size_t from = address.find_first_not_of(' ');
	const std::string a = from == std::string::npos ? "" : rv::Cut(address, from);
	return a.size() == 38 && a.starts_with("relay:") && a.find_first_not_of("0123456789abcdef", 6) == std::string::npos ? rv::Cut(a, 6) : "";
}

struct Bridge::Works {
	struct Line {
		std::string who;
		uint32_t number = 0;
		bool caller = false;               ///< This side has called.
		Socket socket = NONE;              ///< To our own Wire.
		bool open = false;                 ///< Else the call to our own Wire is still on its way.
		std::vector<uint8_t> out;          ///< A whole packet that waits for room in the service.
		std::vector<uint8_t> in;           ///< For our own Wire.
		size_t at = 0;                     ///< So much of `in` is there.
		bool ending = false;               ///< Our own side has ended: goes when `out` is empty.
		bool ended = false;                ///< The other side has: goes when `in` is empty.
	};
	/** Waits for the one call of our own Wire. */
	struct Ear { std::string who; Socket socket = NONE; double until = 0; };

	std::unique_ptr<Service> service;
	std::list<Line> lines;
	std::list<Ear> ears;
	std::map<std::string, double> quiet;   ///< Who has no line any more, and until when the last words may be on their way.
	uint16_t port = 0;

	std::vector<uint8_t> Packet(uint8_t what, const Line &l) const { const uint32_t n = l.number; return {uint8_t(what | (l.caller ? FROM_CALLER : 0)), uint8_t(n >> 24), uint8_t(n >> 16), uint8_t(n >> 8), uint8_t(n)}; }
	void End(Line &l) { if (l.socket != NONE) Shut(l.socket); l.socket = NONE; l.in.clear(); l.at = 0; l.ending = true; }
	static sockaddr_in Here(uint16_t port, uint32_t address = INADDR_LOOPBACK) { sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(address); a.sin_port = htons(port); return a; }

	void Called(const std::string &who, uint32_t number)
	{
		Line l;
		l.who = who; l.number = number;
		const auto same = std::count_if(this->lines.begin(), this->lines.end(), [&](const Line &o) { return o.who == who && !o.caller; });
		l.socket = this->port && int(this->lines.size()) < MOST_LINES && same < LINES_EACH ? ::socket(AF_INET, SOCK_STREAM, 0) : NONE;
		if (l.socket != NONE) {
			NoWaiting(l.socket);
			/* Each player has the same address each time, so that a ban and the wait after wrong passwords hold for one player. A Mac only has 127.0.0.1. */
			const secret::Key k = secret::Sha256(reinterpret_cast<const uint8_t *>(who.data()), who.size());
			const sockaddr_in own = Here(0, 127u << 24 | uint32_t(1 + k[0] % 254) << 16 | uint32_t(k[1]) << 8 | uint32_t(1 + k[2] % 254)), to = Here(this->port);
			::bind(l.socket, reinterpret_cast<const sockaddr *>(&own), sizeof own);
			if (::connect(l.socket, reinterpret_cast<const sockaddr *>(&to), sizeof to) != 0 && !Later(Error())) { Shut(l.socket); l.socket = NONE; }
		}
		if (l.socket == NONE) { l.out = this->Packet(CLOSE, l); l.ending = true; }
		this->lines.push_back(std::move(l));
	}
	void Heard(const std::string &who, const uint8_t *b, size_t n)
	{
		if (n < HEAD) return;
		const uint8_t what = b[0] & 0x7f;
		const bool caller = (b[0] & FROM_CALLER) == 0; // Ours, when it comes from who was called.
		const uint32_t number = uint32_t(b[1]) << 24 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 8 | b[4];
		const auto l = std::find_if(this->lines.begin(), this->lines.end(), [&](const Line &o) { return o.who == who && o.number == number && o.caller == caller; });
		if (what == OPEN && !caller && l == this->lines.end()) this->Called(who, number);
		else if (l == this->lines.end()) return;
		else if (what == DATA && !l->ended && l->socket != NONE) {
			if (l->in.size() + n > MOST_KEPT) { this->End(*l); return; }
			l->in.insert(l->in.end(), b + HEAD, b + n);
		} else if (what == CLOSE) l->ended = true;
	}
	/** False: this line is over. */
	bool Carry(Line &l, int &left)
	{
		if (l.socket != NONE && !l.open) {
			Watched w{};
			w.fd = l.socket; w.events = POLLOUT;
			if (Ask(&w, 1, 0) > 0) { if (w.revents & (POLLERR | POLLHUP)) this->End(l); else l.open = true; }
		}
		while (l.open && l.socket != NONE && l.at < l.in.size()) {
			const auto n = ::send(l.socket, reinterpret_cast<const char *>(l.in.data() + l.at), int(std::min<size_t>(l.in.size() - l.at, 1 << 20)), QUIET);
			if (n < 0) { if (!Later(Error())) this->End(l); break; }
			l.at += size_t(n);
		}
		if (l.at == l.in.size()) { l.in.clear(); l.at = 0; }
		else if (l.at > 1 << 20) { l.in.erase(l.in.begin(), l.in.begin() + ptrdiff_t(l.at)); l.at = 0; }
		if (l.ended && (l.in.empty() || l.socket == NONE)) { if (l.socket != NONE) Shut(l.socket); return false; }
		for (; left > 0; left--) {
			if (l.out.empty()) {
				if (l.ending || !l.open) break;
				uint8_t got[PACKET - HEAD];
				const auto n = ::recv(l.socket, reinterpret_cast<char *>(got), int(sizeof got), 0);
				if (n < 0 && Later(Error())) break;
				if (n <= 0) this->End(l);
				l.out = this->Packet(n > 0 ? DATA : CLOSE, l);
				if (n > 0) l.out.insert(l.out.end(), got, got + n);
			}
			if (!this->service->Send(l.who, l.out.data(), l.out.size())) break;
			const bool last = (l.out[0] & 0x7f) == CLOSE;
			l.out.clear();
			if (last) return false;
			if (l.ending) l.out = this->Packet(CLOSE, l);
		}
		if (l.ending && l.out.empty()) l.out = this->Packet(CLOSE, l);
		return true;
	}
};

Bridge::Bridge(std::unique_ptr<Service> service) : works(std::make_unique<Works>()) { online::Begin(); this->works->service = std::move(service); }
Bridge::~Bridge()
{
	for (Works::Line &l : this->works->lines) if (l.socket != NONE) Shut(l.socket);
	for (Works::Ear &e : this->works->ears) Shut(e.socket);
}
void Bridge::Begin() { this->works->service->Begin(); }
std::string Bridge::Own() const { const std::string name = this->works->service->Own(); return name.empty() ? "" : "relay:" + name; }
std::string Bridge::Problem() const { return this->works->service->Problem(); }
void Bridge::Host(uint16_t port) { this->works->port = port; this->works->service->Hosts(port != 0); }

std::string Bridge::Reach(const std::string &name)
{
	Works &w = *this->works;
	if (w.ears.size() >= 8) return "";
	const Socket s = ::socket(AF_INET, SOCK_STREAM, 0);
	if (s == NONE) return "";
	sockaddr_in a = Works::Here(0);
	socklen_t size = sizeof a;
	if (::bind(s, reinterpret_cast<const sockaddr *>(&a), sizeof a) != 0 || ::listen(s, 1) != 0 || ::getsockname(s, reinterpret_cast<sockaddr *>(&a), &size) != 0) { Shut(s); return ""; }
	NoWaiting(s);
	w.ears.push_back({name, s, Seconds() + 60});
	/* Finding each other takes the service some seconds. So it begins now, while Wire tries the other addresses. */
	const uint8_t knock[HEAD] = {KNOCK | FROM_CALLER, 0, 0, 0, 0};
	w.service->Send(name, knock, HEAD);
	return "127.0.0.1:" + std::to_string(ntohs(a.sin_port));
}

void Bridge::Update()
{
	Works &w = *this->works;
	for (auto e = w.ears.begin(); e != w.ears.end();) {
		const Socket s = ::accept(e->socket, nullptr, nullptr);
		if (s == NONE && Seconds() < e->until) { ++e; continue; }
		if (s != NONE) {
			NoWaiting(s);
			Works::Line l;
			l.who = e->who; l.number = uint32_t(secret::RandomNumber()); l.caller = l.open = true; l.socket = s;
			l.out = w.Packet(OPEN, l);
			w.lines.push_back(std::move(l));
		}
		else w.quiet[e->who] = Seconds();
		Shut(e->socket);
		e = w.ears.erase(e);
	}
	w.service->Update([&w](const std::string &who, const uint8_t *b, size_t n) { w.Heard(who, b, n); }, [&w](const std::string &who) { for (Works::Line &l : w.lines) if (l.who == who) l.ended = true; });
	int left = PACKETS_AT_ONCE;
	for (auto l = w.lines.begin(); l != w.lines.end();) if (w.Carry(*l, left)) ++l; else { w.quiet[l->who] = Seconds() + 5; l = w.lines.erase(l); }
	if (w.lines.size() > 1) w.lines.splice(w.lines.end(), w.lines, w.lines.begin()); // Another one is first the next time.
	for (auto q = w.quiet.begin(); q != w.quiet.end();) {
		const bool talks = std::any_of(w.lines.begin(), w.lines.end(), [&](const Works::Line &l) { return l.who == q->first; }) || std::any_of(w.ears.begin(), w.ears.end(), [&](const Works::Ear &e) { return e.who == q->first; });
		if (!talks && Seconds() < q->second) { ++q; continue; }
		if (!talks) w.service->Forget(q->first);
		q = w.quiet.erase(q);
	}
}

} // namespace rv::online
