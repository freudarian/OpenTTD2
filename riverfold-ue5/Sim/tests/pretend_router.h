// Riverfold: a pretended router inside this computer, for the tests of playing over the internet.
#pragma once
#include "rv/router.h"
#include "../src/sockets.h"
#include <atomic>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

namespace pretend {

namespace online = rv::online;

using namespace rv::online;
using Bytes = std::vector<uint8_t>;
using Router = rv::online::Router;

/** What kind of router it is. */
struct Kind {
	bool pcp = false, pmp = false, upnp = false;
	std::string outside = "203.0.113.7";
	bool refuses = false, for_ever = false, taken = false, pieces = false, elsewhere = false, wall = false;
};
/** Plays a router until it ends. */
struct Home {
	Kind kind;
	Socket ask = NONE, find = NONE, page = NONE;
	uint16_t ask_port = 0, find_port = 0, page_port = 0;
	std::mutex lock;
	std::set<int> open;                    ///< The outer ports that it lets through.
	std::set<std::string> holes;
	std::vector<std::string> leases;
	std::atomic<bool> stop{false};
	std::thread thread;

	explicit Home(Kind k) : kind(std::move(k))
	{
		Begin();
		auto make = [](int type, uint16_t &port) {
			const Socket s = ::socket(AF_INET, type, 0);
			sockaddr_in a{};
			a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
			socklen_t size = sizeof a;
			::bind(s, reinterpret_cast<const sockaddr *>(&a), sizeof a);
			::getsockname(s, reinterpret_cast<sockaddr *>(&a), &size);
			port = ntohs(a.sin_port);
			return s;
		};
		this->ask = make(SOCK_DGRAM, this->ask_port); this->find = make(SOCK_DGRAM, this->find_port); this->page = make(SOCK_STREAM, this->page_port);
		::listen(this->page, 8);
		this->thread = std::thread([this] { this->Run(); });
	}
	~Home() { this->stop = true; this->thread.join(); for (Socket s : {this->ask, this->find, this->page}) online::Shut(s); }
	Router::Where Where(std::string six = {}) const { return {"127.0.0.1", this->ask_port, this->find_port, std::move(six)}; }
	std::set<int> Opened() { std::lock_guard hold(this->lock); return this->open; }
	size_t Holes() { std::lock_guard hold(this->lock); return this->holes.size(); }

	static std::string Between(const std::string &t, const std::string &tag) { const size_t a = t.find("<" + tag + ">"), b = t.find("</" + tag + ">"); return a == std::string::npos || b == std::string::npos ? "" : t.substr(a + tag.size() + 2, b - a - tag.size() - 2); }
	static std::string Wrong(int n) { return "<s:Fault><detail><UPnPError><errorCode>" + std::to_string(n) + "</errorCode></UPnPError></detail></s:Fault>"; }

	/** An answer of PCP or NAT-PMP, or nothing. */
	Bytes Packet(const Bytes &b)
	{
		in_addr out{};
		::inet_pton(AF_INET, this->kind.outside.c_str(), &out);
		const uint8_t *o = reinterpret_cast<const uint8_t *>(&out);
		if (b.size() == 60 && b[0] == 2) {
			if (!this->kind.pcp) return this->kind.pmp ? Bytes{0, 0x81, 0, 1, 0, 0, 0, 0} : Bytes{};
			Bytes a = b;
			a[1] = 0x81; a[3] = 0;
			std::fill(a.begin() + 8, a.begin() + 24, uint8_t(0));
			std::copy(o, o + 4, a.begin() + 56);
			const int port = b[40] << 8 | b[41];
			if (b[4] | b[5] | b[6] | b[7]) this->open.insert(port); else this->open.erase(port);
			return a;
		}
		if (!this->kind.pmp || b.size() < 2 || b[0] != 0) return {};
		if (b[1] == 0) return {0, 128, 0, 0, 0, 0, 0, 1, o[0], o[1], o[2], o[3]};
		if (b[1] != 2 || b.size() != 12) return {};
		const int port = b[4] << 8 | b[5];
		const bool on = b[8] | b[9] | b[10] | b[11];
		if (on) this->open.insert(port); else this->open.erase(port);
		return {0, 130, 0, 0, 0, 0, 0, 1, b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11]};
	}
	/** An answer to a page or an order: the number and the text. */
	std::pair<int, std::string> Page(const std::string &q)
	{
		if (q.starts_with("GET /about.xml ")) return {200, "<?xml version=\"1.0\"?><root><device><serviceList><service><serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType><controlURL>/other</controlURL></service>"
			"<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><controlURL>/way</controlURL></service>" + std::string(this->kind.wall ? "<service><serviceType>urn:schemas-upnp-org:service:WANIPv6FirewallControl:1</serviceType><controlURL>/wall</controlURL></service>" : "") + "</serviceList></device></root>"};
		auto is = [&](const char *what) { return q.find(std::string("#") + what + "\"") != std::string::npos; };
		if (q.starts_with("POST /way ")) {
			const int outer = std::atoi(Between(q, "NewExternalPort").c_str());
			if (is("GetExternalIPAddress")) return {200, "<NewExternalIPAddress>" + this->kind.outside + "</NewExternalIPAddress>"};
			if (is("AddPortMapping")) {
				const std::string lease = Between(q, "NewLeaseDuration");
				this->leases.push_back(lease);
				if (this->kind.refuses) return {500, Wrong(606)};
				if (this->kind.for_ever && lease != "0") return {500, Wrong(725)};
				if (this->kind.taken && outer == 28477) return {500, Wrong(718)};
				if (Between(q, "NewInternalClient") != "127.0.0.1" || Between(q, "NewInternalPort") != "28477") return {500, Wrong(402)};
				this->open.insert(outer);
				return {200, "<ok/>"};
			}
			if (is("DeletePortMapping")) { this->open.erase(outer); return {200, "<ok/>"}; }
		}
		if (q.starts_with("POST /wall ")) {
			if (is("GetFirewallStatus")) return {200, "<FirewallEnabled>1</FirewallEnabled><InboundPinholeAllowed>1</InboundPinholeAllowed>"};
			if (is("AddPinhole")) { this->holes.insert("7"); return {200, "<UniqueID>7</UniqueID>"}; }
			if (is("DeletePinhole")) { this->holes.erase(Between(q, "UniqueID")); return {200, "<ok/>"}; }
		}
		return {404, ""};
	}
	void Run()
	{
		while (!this->stop) {
			Watched w[3] = {};
			w[0].fd = this->ask; w[1].fd = this->find; w[2].fd = this->page;
			for (Watched &x : w) x.events = POLLIN;
			if (online::Ask(w, 3, 20) <= 0) continue;
			std::lock_guard hold(this->lock);
			char got[8192];
			sockaddr_in a{};
			socklen_t size = sizeof a;
			if (w[0].revents & POLLIN) {
				const auto n = ::recvfrom(this->ask, got, sizeof got, 0, reinterpret_cast<sockaddr *>(&a), &size);
				if (n > 0) if (const Bytes b = this->Packet(Bytes(got, got + n)); !b.empty()) ::sendto(this->ask, reinterpret_cast<const char *>(b.data()), int(b.size()), 0, reinterpret_cast<const sockaddr *>(&a), size);
			}
			if (w[1].revents & POLLIN) {
				const auto n = ::recvfrom(this->find, got, sizeof got, 0, reinterpret_cast<sockaddr *>(&a), &size);
				const std::string t = "HTTP/1.1 200 OK\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nLocation: http://" + std::string(this->kind.elsewhere ? "127.0.0.2" : "127.0.0.1") + ":" + std::to_string(this->page_port) + "/about.xml\r\n\r\n";
				if (n > 0 && this->kind.upnp) ::sendto(this->find, t.data(), int(t.size()), 0, reinterpret_cast<const sockaddr *>(&a), size);
			}
			if (w[2].revents & POLLIN) {
				const Socket s = ::accept(this->page, nullptr, nullptr);
				std::string q;
				for (size_t all = std::string::npos; q.size() < all;) {
					const auto n = ::recv(s, got, sizeof got, 0);
					if (n <= 0) break;
					q.append(got, size_t(n));
					if (const size_t head = q.find("\r\n\r\n"); head != std::string::npos) { const size_t l = q.find("Content-Length: "); all = head + 4 + (l < head ? size_t(std::atoi(q.c_str() + l + 16)) : 0); }
				}
				const auto [code, text] = this->Page(q);
				std::string t = "HTTP/1.1 " + std::to_string(code) + " x\r\n";
				if (!this->kind.pieces) t += "Content-Length: " + std::to_string(text.size()) + "\r\n\r\n" + text;
				else {
					t += "Transfer-Encoding: chunked\r\n\r\n";
					char number[20];
					for (size_t i = 0; i < text.size(); i += 50) { const std::string part = text.substr(i, 50); std::snprintf(number, sizeof number, "%zx\r\n", part.size()); t += number + part + "\r\n"; }
					t += "0\r\n\r\n";
				}
				::send(s, t.data(), int(t.size()), QUIET);
				online::Shut(s);
			}
		}
	}
};

} // namespace pretend
