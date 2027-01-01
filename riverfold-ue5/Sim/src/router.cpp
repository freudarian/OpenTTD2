// Riverfold: asks the router at home to let friends in from outside.
#include "rv/router.h"
#include "rv/safe.h"
#include "rv/secret.h"
#include "sockets.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>
#ifdef _WIN32
#	include <iphlpapi.h>
#	ifdef _MSC_VER
#		pragma comment(lib, "iphlpapi.lib")
#	endif
#elif defined(__linux__)
#	include <cstdio>
#endif

namespace rv::online {
namespace {

using Bytes = std::vector<uint8_t>;
constexpr uint32_t LEASE = 7200;           ///< Seconds that the router keeps it open when this computer is gone without a word.
constexpr size_t LONGEST = 256 * 1024;     ///< Of what a router says about itself.

/** The address of the router. Empty: there is none, or this system doesn't tell. */
std::string Gateway()
{
	in_addr a{};
#ifdef _WIN32
	MIB_IPFORWARDROW row{};
	if (GetBestRoute(htonl(0xc0000201u), 0, &row) != NO_ERROR) return "";
	a.s_addr = row.dwForwardNextHop;
#elif defined(__linux__)
	std::FILE *f = std::fopen("/proc/net/route", "r");
	if (!f) return "";
	char line[256];
	unsigned long to = 0, by = 0;
	while (std::fgets(line, sizeof line, f)) if (std::sscanf(line, "%*s %lx %lx", &to, &by) == 2 && to == 0 && by != 0) { a.s_addr = uint32_t(by); break; }
	std::fclose(f);
#else
	// shortcut: on a Mac the first address of the net, as nearly every home has it. Elsewhere only UPnP finds the router. Ask the system (sysctl, NET_RT_FLAGS) when that is not enough.
	if (::inet_pton(AF_INET, OwnAddress().c_str(), &a) != 1) return "";
	a.s_addr = htonl((ntohl(a.s_addr) & 0xffffff00u) | 1);
#endif
	char text[INET_ADDRSTRLEN] = "";
	return a.s_addr && ::inet_ntop(AF_INET, &a, text, sizeof text) ? text : "";
}

bool Place(const std::string &address, uint16_t port, sockaddr_in &to)
{
	to = {};
	to.sin_family = AF_INET; to.sin_port = htons(port);
	return ::inet_pton(AF_INET, address.c_str(), &to.sin_addr) == 1;
}
std::string TextOf(const in_addr &a) { char text[INET_ADDRSTRLEN] = ""; return ::inet_ntop(AF_INET, &a, text, sizeof text) ? text : ""; }
/** A socket to one place. It closes itself. */
struct Line {
	Socket s = NONE;
	Line(int kind, const std::string &address, uint16_t port)
	{
		sockaddr_in to;
		if (!Place(address, port, to) || (this->s = ::socket(AF_INET, kind, 0)) == NONE) return;
		NoWaiting(this->s);
		if (::connect(this->s, reinterpret_cast<const sockaddr *>(&to), sizeof to) != 0 && !Later(Error())) { Shut(this->s); this->s = NONE; }
	}
	~Line() { if (this->s != NONE) Shut(this->s); }
	Line(const Line &) = delete;
	Line &operator=(const Line &) = delete;
	std::string Own() const                ///< The address of this computer that the other side sees.
	{
		sockaddr_in a{};
		socklen_t size = sizeof a;
		return this->s != NONE && ::getsockname(this->s, reinterpret_cast<sockaddr *>(&a), &size) == 0 ? TextOf(a.sin_addr) : "";
	}
};

void Put(Bytes &b, uint32_t v, int bytes) { for (int i = bytes - 1; i >= 0; i--) b.push_back(uint8_t(v >> (8 * i))); }
uint32_t Get(const uint8_t *b, int bytes) { uint32_t v = 0; for (int i = 0; i < bytes; i++) v = v << 8 | b[i]; return v; }
/** An old address as a new one: ten times 0, twice 255, and the address. */
void PutOld(Bytes &b, const in_addr &a) { b.insert(b.end(), 10, 0); b.insert(b.end(), 2, 255); const uint8_t *p = reinterpret_cast<const uint8_t *>(&a); b.insert(b.end(), p, p + 4); }

/** What stands between <tag> and </tag>, from `at` on, and the place behind it. */
std::string Inside(const std::string &text, const std::string &tag, size_t &at)
{
	const size_t a = text.find("<" + tag + ">", at), b = a == std::string::npos ? a : text.find("</" + tag + ">", a);
	at = b;
	return b == std::string::npos ? "" : rv::Cut(text, a + tag.size() + 2, b - a - tag.size() - 2);
}
std::string Inside(const std::string &text, const std::string &tag) { size_t at = 0; return Inside(text, tag, at); }

struct Link { std::string host, path; uint16_t port = 80; };
/** "http://192.168.1.1:5000/desc.xml". Only on the computer `host`: a router may not send us to another one. */
bool ReadLink(const std::string &text, const std::string &host, Link &out)
{
	const std::string begin = "http://" + host;
	for (char c : text) if (c <= ' ' || c > '~') return false;
	if (!text.starts_with(begin)) return false;
	const size_t slash = std::min(text.find('/', begin.size()), text.size());
	const std::string port = rv::Cut(text, begin.size(), slash - begin.size());
	out = {host, slash < text.size() ? rv::Cut(text, slash) : "/", 80};
	if (port.empty()) return true;
	const int64_t n = port[0] == ':' ? NumberIn(rv::Cut(port, 1)) : 0;
	out.port = uint16_t(n);
	return n >= 1 && n <= 65535;
}

} // namespace

bool IsPublic(const std::string &address)
{
	std::string host;
	uint16_t port = 0;
	if (!ReadAddress(address, host, port)) return false;
	in_addr four{};
	in6_addr six{};
	if (::inet_pton(AF_INET, host.c_str(), &four) == 1) {
		const uint32_t n = ntohl(four.s_addr);
		return !HomeNumber(n) && n >> 22 != 0x64400000u >> 22 && n >> 24 != 0 && n >> 28 < 14;
	}
	if (::inet_pton(AF_INET6, host.c_str(), &six) != 1) return false;
	const uint8_t *b = reinterpret_cast<const uint8_t *>(&six);
	return (b[0] & 0xe0) == 0x20 && Get(b, 4) != 0x20010000u && Get(b, 2) != 0x2002u; // Without the old ways of packing a new address into an old one: those rarely let anybody in.
}

struct Router::Works {
	std::mutex lock;                       ///< For what comes now, until the thread.
	std::condition_variable wake;
	uint16_t port = 0;                     ///< 0: nothing may be open.
	Where where;
	Answer now;
	std::atomic<uint32_t> round{0};        ///< Goes up with each wish.
	std::atomic<bool> stop{false};
	std::thread thread;

	/* Only for the thread. */
	uint32_t at = 0;                       ///< The wish that it works on.
	double until = 0;                      ///< When it has to be ready, while it cleans up. Else 0.
	secret::Key nonce = secret::RandomKey(); ///< A router knows by this who may end it.
	enum class How : uint8_t { None, Pcp, Pmp, Upnp };
	struct Held { How how = How::None; uint16_t port = 0, outer = 0; std::string router; uint16_t ask = 0; Link link; std::string service; } held;
	struct Hole { Link link; std::string id; } hole; ///< For the new address.

	bool Over() const { return this->until > 0 ? Seconds() > this->until : this->stop || this->round != this->at; }
	/** Waits until there is something to read or write. False: it took too long, or nobody wants it any more. */
	bool Wait(Socket s, short what, double end)
	{
		while (!this->Over() && Seconds() < end) {
			Watched w{};
			w.fd = s; w.events = what;
			if (rv::online::Ask(&w, 1, 50) > 0) return true;
		}
		return false;
	}

	/* ---- PCP and NAT-PMP */
	static Bytes PcpMap(const secret::Key &nonce, const in_addr &own, uint16_t port, uint32_t seconds)
	{
		Bytes b{2, 1, 0, 0};
		Put(b, seconds, 4); PutOld(b, own);
		b.insert(b.end(), nonce.begin(), nonce.begin() + 12);
		Put(b, IPPROTO_TCP << 24, 4); Put(b, port, 2); Put(b, port, 2); PutOld(b, {});
		return b;
	}
	static Bytes PmpMap(uint16_t port, uint32_t seconds) { Bytes b{0, 2, 0, 0}; Put(b, port, 2); Put(b, seconds ? port : 0, 2); Put(b, seconds, 4); return b; }
	/** Asks again and again, each time after a longer while, until `heard` has enough. */
	template <class Heard> bool Exchange(const Line &l, const std::vector<Bytes> &asks, double seconds, Heard heard)
	{
		const double end = Seconds() + seconds;
		for (double pause = .25; !this->Over() && Seconds() < end; pause *= 2) {
			for (const Bytes &b : asks) ::send(l.s, reinterpret_cast<const char *>(b.data()), int(b.size()), QUIET);
			for (const double next = std::min(end, Seconds() + pause); this->Wait(l.s, POLLIN, next);) {
				uint8_t got[1100];
				const auto n = ::recv(l.s, reinterpret_cast<char *>(got), sizeof got, 0);
				if (n < 0 && !Later(Error())) return false; // Nobody listens there.
				if (n > 0 && heard(got, size_t(n))) return true;
			}
		}
		return false;
	}
	/** @param outside The address of the router on the internet, when it says so. */
	bool AskPackets(const std::string &router, uint16_t ask, uint16_t port, std::string &outside)
	{
		const Line l(SOCK_DGRAM, router, ask);
		in_addr own{};
		if (l.s == NONE || ::inet_pton(AF_INET, l.Own().c_str(), &own) != 1) return false;
		const double began = Seconds();
		bool good = false, older = false, no = false;
		uint16_t outer = 0;
		this->Exchange(l, {PcpMap(this->nonce, own, port, LEASE), Bytes{0, 0}}, 2, [&](const uint8_t *b, size_t n) {
			if (n >= 60 && b[0] == 2 && b[1] == 0x81 && b[3] == 0 && std::equal(b + 24, b + 36, this->nonce.begin()) && b[36] == IPPROTO_TCP && Get(b + 40, 2) == port) {
				in_addr a;
				std::memcpy(&a, b + 56, 4);
				outside = TextOf(a); outer = uint16_t(Get(b + 42, 2));
				return good = true;
			}
			if (n >= 12 && b[0] == 0 && b[1] == 128 && Get(b + 2, 2) == 0) { in_addr a; std::memcpy(&a, b + 8, 4); outside = TextOf(a); older = true; }
			else if (n >= 4 && (b[1] & 0x80)) no = true; // Not this way, or not allowed.
			return older && (no || Seconds() - began > .6);
		});
		if (good) { this->held = {How::Pcp, port, outer, router, ask, {}, {}}; return true; }
		if (!older || this->Over()) return false;
		good = this->Exchange(l, {PmpMap(port, LEASE)}, 2, [&](const uint8_t *b, size_t n) { if (n < 16 || b[0] != 0 || b[1] != 130 || Get(b + 8, 2) != port) return false; outer = Get(b + 2, 2) ? uint16_t(0) : uint16_t(Get(b + 10, 2)); return true; }) && outer;
		if (good) this->held = {How::Pmp, port, outer, router, ask, {}, {}};
		return good;
	}

	/* ---- UPnP */
	/** One question to a small web page of the router. Gives the number of the answer, or 0. */
	int Fetch(const Link &to, const std::string &ask, std::string &body)
	{
		const Line l(SOCK_STREAM, to.host, to.port);
		const double end = Seconds() + 4;
		std::string all;
		for (size_t sent = 0; sent < ask.size();) {
			if (l.s == NONE || !this->Wait(l.s, POLLOUT, end)) return 0;
			const auto n = ::send(l.s, ask.data() + sent, int(ask.size() - sent), QUIET);
			if (n < 0 && !Later(Error())) return 0;
			sent += n > 0 ? size_t(n) : 0;
		}
		size_t head = std::string::npos, size = std::string::npos;
		bool pieces = false;
		while (all.size() < LONGEST && (head == std::string::npos || size == std::string::npos || all.size() - head < size) && this->Wait(l.s, POLLIN, end)) {
			char got[4096];
			const auto n = ::recv(l.s, got, sizeof got, 0);
			if (n < 0 && Later(Error())) continue;
			if (n <= 0) break;
			all.append(got, size_t(n));
			if (head != std::string::npos || (head = all.find("\r\n\r\n")) == std::string::npos) continue;
			head += 4;
			std::string low = rv::Cut(all, 0, head);
			for (char &c : low) if (c >= 'A' && c <= 'Z') c = char(c + 32);
			pieces = low.find("\r\ntransfer-encoding: chunked") != std::string::npos;
			if (const size_t a = low.find("\r\ncontent-length:"); a != std::string::npos && !pieces) {
				const size_t from = low.find_first_not_of(' ', a + 17);
				if (const int64_t n = NumberIn(rv::Cut(low, from, low.find('\r', from) - from), -1); n >= 0) size = size_t(n);
			}
			if (pieces) size = std::string::npos;
		}
		if (head == std::string::npos || !all.starts_with("HTTP/1.")) return 0;
		body.clear();
		if (!pieces) body = rv::Cut(all, head);
		else for (size_t at = head; at < all.size();) {
			size_t n = 0;
			const size_t line = all.find("\r\n", at);
			if (line == std::string::npos || std::from_chars(all.data() + at, all.data() + line, n, 16).ec != std::errc() || !n || n > LONGEST) break;
			body += rv::Cut(all, line + 2, n);
			at = line + 2 + n + 2;
		}
		return int(NumberIn(rv::Cut(all, 9, 3)));
	}
	/** Gives 0 when it worked, else the number of what was wrong. */
	int Order(const Link &to, const std::string &service, const std::string &what, const std::vector<std::pair<std::string, std::string>> &with, std::string &body)
	{
		std::string text = "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:" + what + " xmlns:u=\"" + service + "\">";
		for (const auto &[name, value] : with) text += "<" + name + ">" + value + "</" + name + ">";
		text += "</u:" + what + "></s:Body></s:Envelope>\r\n";
		const int code = this->Fetch(to, "POST " + to.path + " HTTP/1.1\r\nHost: " + to.host + ":" + std::to_string(to.port) + "\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + service + "#" + what + "\"\r\nContent-Length: " + std::to_string(text.size()) + "\r\nConnection: close\r\n\r\n" + text, body);
		return code == 200 ? 0 : std::max(1, int(NumberIn(Inside(body, "errorCode"))));
	}
	/** The pages where routers of this home describe themselves. The one that this computer uses comes first. */
	std::vector<Link> Find(const std::string &router, const std::string &own)
	{
		std::vector<Link> out;
		const Socket s = ::socket(AF_INET, SOCK_DGRAM, 0);
		if (s == NONE) return out;
		NoWaiting(s);
		sockaddr_in from;
		Place(own, 0, from);
		::bind(s, reinterpret_cast<const sockaddr *>(&from), sizeof from);
		setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char *>(&from.sin_addr), sizeof from.sin_addr);
		const double began = Seconds();
		bool first = false;
		for (int turn = 0; turn < 2 && !first; turn++) {
			for (const std::string &to : {router, std::string("239.255.255.250")}) for (const char *kind : {"1", "2"}) {
				sockaddr_in a;
				if (!Place(to, to == router ? this->where.find : uint16_t(1900), a) || (to != router && !this->where.router.empty())) continue;
				const std::string ask = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:" + std::string(kind) + "\r\n\r\n";
				::sendto(s, ask.data(), int(ask.size()), QUIET, reinterpret_cast<const sockaddr *>(&a), sizeof a);
			}
			while (!first && this->Wait(s, POLLIN, began + 1.3 * (turn + 1))) {
				char got[2048];
				sockaddr_in a{};
				socklen_t size = sizeof a;
				const auto n = ::recvfrom(s, got, sizeof got, 0, reinterpret_cast<sockaddr *>(&a), &size);
				if (n <= 0 || !HomeNumber(ntohl(a.sin_addr.s_addr))) continue;
				const std::string text(got, size_t(n)), who = TextOf(a.sin_addr);
				std::string low = text;
				for (char &c : low) if (c >= 'A' && c <= 'Z') c = char(c + 32);
				size_t at = low.find("\r\nlocation:");
				if (at == std::string::npos || (at = low.find_first_not_of(' ', at + 11)) == std::string::npos) continue;
				Link link;
				if (!ReadLink(rv::Cut(text, at, low.find('\r', at) - at), who, link) || out.size() >= 4) continue;
				if (std::any_of(out.begin(), out.end(), [&](const Link &o) { return o.host == link.host && o.port == link.port && o.path == link.path; })) continue;
				first = who == router;
				out.insert(first ? out.begin() : out.end(), link);
			}
		}
		Shut(s);
		return out;
	}
	/** @param four Whether the old address is still wanted. @param six The new one of this computer, or nothing. */
	void AskUpnp(const std::string &router, const std::string &own, uint16_t port, bool four, const std::string &six, std::string &outside, bool &opened, bool &six_open)
	{
		for (const Link &page : this->Find(router, own)) {
			std::string text, body;
			if (this->Fetch(page, "GET " + page.path + " HTTP/1.1\r\nHost: " + page.host + ":" + std::to_string(page.port) + "\r\nConnection: close\r\n\r\n", text) != 200) continue;
			Link base = page;
			if (const std::string b = Inside(text, "URLBase"); !b.empty()) ReadLink(b, page.host, base);
			for (size_t at = 0; at != std::string::npos;) {
				const std::string part = Inside(text, "service", at), kind = Inside(part, "serviceType"), where = Inside(part, "controlURL");
				Link to{base.host, where, base.port};
				if (where.empty() || (where[0] != '/' && !ReadLink(where, page.host, to) && !ReadLink("http://" + base.host + ":" + std::to_string(base.port) + "/" + where, page.host, to))) continue;
				if (std::any_of(to.path.begin(), to.path.end(), [](char c) { return c <= ' ' || c > '~'; })) continue;
				for (const char *service : {"urn:schemas-upnp-org:service:WANIPConnection:1", "urn:schemas-upnp-org:service:WANIPConnection:2", "urn:schemas-upnp-org:service:WANPPPConnection:1"}) if (kind == service && four && !opened) {
					if (this->Order(to, kind, "GetExternalIPAddress", {}, body) != 0) continue;
					const std::string is = Inside(body, "NewExternalIPAddress");
					in_addr a{};
					if (::inet_pton(AF_INET, is.c_str(), &a) != 1 || a.s_addr == 0) continue; // This line is not in use.
					outside = is;
					uint16_t outer = this->held.how == How::Upnp && this->held.port == port ? this->held.outer : port; // The same as before, or an invitation loses its worth.
					std::string lease = std::to_string(LEASE);
					for (int i = 0; i < 5 && !opened; i++) {
						const int no = this->Order(to, kind, "AddPortMapping", {{"NewRemoteHost", ""}, {"NewExternalPort", std::to_string(outer)}, {"NewProtocol", "TCP"}, {"NewInternalPort", std::to_string(port)}, {"NewInternalClient", own}, {"NewEnabled", "1"}, {"NewPortMappingDescription", "Riverfold"}, {"NewLeaseDuration", lease}}, body);
						if (no == 0) { opened = true; this->held = {How::Upnp, port, outer, router, 0, to, kind}; }
						else if (no == 725 && lease != "0") lease = "0"; // It only knows for ever. Ending it is up to us.
						else if (no == 718) outer = uint16_t(1024 + secret::RandomNumber() % 60000); // Another computer here has this port.
						else break;
					}
				}
				if (const char *wall = "urn:schemas-upnp-org:service:WANIPv6FirewallControl:1"; kind == wall && !six.empty() && !six_open) {
					if (this->Order(to, kind, "GetFirewallStatus", {}, body) != 0) continue;
					if (Inside(body, "FirewallEnabled") == "0") { six_open = true; continue; }
					if (this->Order(to, kind, "AddPinhole", {{"RemoteHost", ""}, {"RemotePort", "0"}, {"InternalClient", six}, {"InternalPort", std::to_string(port)}, {"Protocol", "6"}, {"LeaseTime", std::to_string(LEASE)}}, body) != 0) continue;
					six_open = true;
					this->hole = {to, Inside(body, "UniqueID")};
				}
			}
			if (opened || !four || this->Over()) return;
		}
	}

	/* ---- All of it */
	void Clean()
	{
		this->until = Seconds() + 1.5;
		std::string body;
		if (this->held.how == How::Upnp) this->Order(this->held.link, this->held.service, "DeletePortMapping", {{"NewRemoteHost", ""}, {"NewExternalPort", std::to_string(this->held.outer)}, {"NewProtocol", "TCP"}}, body);
		else if (this->held.how != How::None) {
			const Line l(SOCK_DGRAM, this->held.router, this->held.ask);
			in_addr own{};
			::inet_pton(AF_INET, l.Own().c_str(), &own);
			if (l.s != NONE) this->Exchange(l, {this->held.how == How::Pcp ? PcpMap(this->nonce, own, this->held.port, 0) : PmpMap(this->held.port, 0)}, 1, [](const uint8_t *, size_t n) { return n >= 16; });
		}
		if (const std::string &id = this->hole.id; !id.empty() && id.find_first_not_of("0123456789") == std::string::npos) this->Order(this->hole.link, "urn:schemas-upnp-org:service:WANIPv6FirewallControl:1", "DeletePinhole", {{"UniqueID", id}}, body);
		this->held = {}; this->hole = {};
		this->until = 0;
	}
	Answer Look(uint16_t port)
	{
		Answer a;
		const std::string router = this->where.router.empty() ? Gateway() : this->where.router, end = ":" + std::to_string(port);
		const std::string own = router.empty() ? OwnAddress() : Line(SOCK_DGRAM, router, 9).Own();
		std::string six = this->where.router.empty() ? OwnAddress(true) : this->where.six;
		if (!IsPublic(six)) six.clear();
		if (!six.empty()) a.six = "[" + six + "]" + end;
		if (IsPublic(own)) { a.state = State::Open; a.four = own + end; return a; } // No router in between.
		std::string outside;
		bool opened = !router.empty() && this->AskPackets(router, this->where.ask, port, outside);
		if ((!opened || !six.empty()) && !own.empty() && !this->Over()) this->AskUpnp(router, own, port, !opened, six, outside, opened, a.six_open);
		if (IsPublic(outside)) a.four = outside + ":" + std::to_string(opened ? this->held.outer : port);
		a.state = !outside.empty() && a.four.empty() ? State::Shared : opened ? State::Open : State::Silent;
		return a;
	}
	void Run()
	{
		std::unique_lock hold(this->lock);
		double next = 1e9;                 // Seconds until it asks again.
		while (true) {
			this->wake.wait_for(hold, std::chrono::duration<double>(std::min(next, 1e6)), [this] { return this->stop || this->round != this->at; });
			this->at = this->round;
			const uint16_t want = this->stop ? uint16_t(0) : this->port;
			hold.unlock();
			if (!want || (this->held.port && this->held.port != want)) this->Clean();
			const Answer a = want ? this->Look(want) : Answer{};
			if (a.state == State::Shared && this->held.how != How::None) { const Hole keep = this->hole; this->hole = {}; this->Clean(); this->hole = keep; } // Nobody can come that way.
			hold.lock();
			if (this->stop && !want) return;
			if (this->round != this->at) continue;
			this->now = a;
			next = !want ? 1e9 : a.Reached() ? LEASE / 3. : 600;
		}
	}
};

Router::Router() : works(std::make_shared<Works>()) { Begin(); }
Router::~Router()
{
	{ const std::lock_guard hold(this->works->lock); this->works->stop = true; }
	this->works->wake.notify_all();
	if (this->works->thread.joinable()) this->works->thread.join();
}
void Router::Ask(uint16_t port, const Where &where)
{
	Works &w = *this->works;
	{
		const std::lock_guard hold(w.lock);
		w.port = port; w.where = where;
		w.now = {port ? State::Asking : State::Idle, {}, {}, false};
		w.round++;
	}
	if (port && !w.thread.joinable()) w.thread = std::thread([&w] { w.Run(); }); // throws: no, only when the computer has no room for one more thread, as with memory.
	w.wake.notify_all();
}
void Router::Stop() { this->Ask(0); }
Router::Answer Router::Now() const { const std::lock_guard hold(this->works->lock); return this->works->now; }

} // namespace rv::online
