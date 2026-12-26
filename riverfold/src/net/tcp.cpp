/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file tcp.cpp Connections between computers. Adapted from src/network/core/tcp.cpp, tcp_connect.cpp and tcp_listen.h of OpenTTD. */

#include <algorithm>
#include <vector>

#include "link.h"

#ifdef _WIN32
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	include <winsock2.h>
#	include <ws2tcpip.h>
#else
#	include <cerrno>
#	include <fcntl.h>
#	include <netdb.h>
#	include <netinet/in.h>
#	include <netinet/tcp.h>
#	include <poll.h>
#	include <sys/socket.h>
#	include <unistd.h>
#endif

namespace rf::net {

#ifdef _WIN32
using Socket = SOCKET;
static constexpr Socket NO_SOCKET = INVALID_SOCKET;
static void CloseSocket(Socket s) { closesocket(s); }
static bool WouldWait() { const int e = WSAGetLastError(); return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS; }
static int Poll(pollfd *p) { return WSAPoll(p, 1, 0); }
static bool SetNonBlocking(Socket s)
{
	u_long on = 1;
	return ioctlsocket(s, FIONBIO, &on) == 0;
}
/** Windows wants a call before the first use. */
static void StartSockets()
{
	static const bool started = [] {
		WSADATA data;
		return WSAStartup(MAKEWORD(2, 2), &data) == 0;
	}();
	(void)started;
}
static constexpr int SEND_FLAGS = 0;
#else
using Socket = int;
static constexpr Socket NO_SOCKET = -1;
static void CloseSocket(Socket s) { close(s); }
static bool WouldWait() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR; }
static int Poll(pollfd *p) { return poll(p, 1, 0); }
static bool SetNonBlocking(Socket s) { return fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) == 0; }
static void StartSockets() {}
#	ifdef MSG_NOSIGNAL
static constexpr int SEND_FLAGS = MSG_NOSIGNAL;
#	else
static constexpr int SEND_FLAGS = 0;
#	endif
#endif

static void SetOption(Socket s, int level, int option, int value) { setsockopt(s, level, option, reinterpret_cast<const char *>(&value), sizeof(value)); }

/** Commands are small and must not wait for more. */
static bool Prepare(Socket s)
{
	SetOption(s, IPPROTO_TCP, TCP_NODELAY, 1);
	SetOption(s, SOL_SOCKET, SO_KEEPALIVE, 1);
	return SetNonBlocking(s);
}

static std::string AddressText(const sockaddr_storage &address, socklen_t size)
{
	char text[NI_MAXHOST] = "";
	if (getnameinfo(reinterpret_cast<const sockaddr *>(&address), size, text, sizeof(text), nullptr, 0, NI_NUMERICHOST) != 0) return "?";
	const std::string all = text;
	return all.starts_with("::ffff:") ? all.substr(7) : all; // IPv4 over IPv6.
}

struct Target {
	sockaddr_storage address{};
	socklen_t size = 0;
};

class TcpLink : public Link {
public:
	TcpLink(Socket s, std::string address) : socket(s), address(std::move(address)) {}
	/** Try these addresses, one after another. */
	explicit TcpLink(std::vector<Target> targets) : targets(std::move(targets)) { this->TryNext(); }
	~TcpLink() override { this->TcpLink::Close(); }

	void Send(const uint8_t *data, size_t size) override
	{
		if (!this->IsOpen()) return;
		this->unsent.insert(this->unsent.end(), data, data + size);
		this->TcpLink::Pump();
	}

	void Pump() override
	{
		if (this->connecting) this->CheckConnection();
		if (this->connecting) return;
		while (this->socket != NO_SOCKET && this->sent < this->unsent.size()) {
			const size_t part = std::min<size_t>(this->unsent.size() - this->sent, 1 << 20);
			const auto done = send(this->socket, reinterpret_cast<const char *>(this->unsent.data() + this->sent), static_cast<int>(part), SEND_FLAGS);
			if (done > 0) {
				this->sent += static_cast<size_t>(done);
				continue;
			}
			if (!WouldWait()) this->Close();
			break;
		}
		if (this->sent == this->unsent.size() || this->sent > (4 << 20)) {
			this->unsent.erase(this->unsent.begin(), this->unsent.begin() + static_cast<ptrdiff_t>(this->sent));
			this->sent = 0;
		}
	}

	void Receive(Bytes &to) override
	{
		if (this->connecting) this->CheckConnection();
		if (this->connecting) return;
		constexpr size_t PART = 64 << 10, MOST = 4 << 20;
		for (size_t total = 0; this->socket != NO_SOCKET && total < MOST;) {
			const size_t before = to.size();
			to.resize(before + PART);
			const auto got = recv(this->socket, reinterpret_cast<char *>(to.data() + before), static_cast<int>(PART), 0);
			const bool wait = got < 0 && WouldWait();
			to.resize(before + (got > 0 ? static_cast<size_t>(got) : 0));
			if (got <= 0) {
				if (!wait) this->Close();
				break;
			}
			total += static_cast<size_t>(got);
		}
	}

	bool IsOpen() const override { return this->socket != NO_SOCKET; }
	void Close() override
	{
		if (this->socket != NO_SOCKET) CloseSocket(this->socket);
		this->socket = NO_SOCKET;
		this->connecting = false;
	}
	size_t Unsent() const override { return this->unsent.size() - this->sent; }
	std::string Address() const override { return this->address; }

private:
	Socket socket = NO_SOCKET;
	std::string address;
	std::vector<Target> targets; ///< Still to try.
	bool connecting = false;
	Bytes unsent;
	size_t sent = 0;

	void TryNext()
	{
		this->Close();
		while (!this->targets.empty() && this->socket == NO_SOCKET) {
			const Target t = this->targets.front();
			this->targets.erase(this->targets.begin());
			this->address = AddressText(t.address, t.size);
			this->socket = ::socket(t.address.ss_family, SOCK_STREAM, IPPROTO_TCP);
			if (this->socket == NO_SOCKET) continue;
			if (Prepare(this->socket) && (connect(this->socket, reinterpret_cast<const sockaddr *>(&t.address), t.size) == 0 || WouldWait())) {
				this->connecting = true;
			} else {
				this->Close();
			}
		}
	}

	void CheckConnection()
	{
		pollfd p{};
		p.fd = this->socket;
		p.events = POLLOUT;
		if (Poll(&p) <= 0) return;
		int error = 0;
		socklen_t size = sizeof(error);
		getsockopt(this->socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&error), &size);
		if (error != 0 || (p.revents & (POLLERR | POLLHUP)) != 0) return this->TryNext();
		this->connecting = false;
	}
};

std::unique_ptr<Link> Connect(const std::string &host, uint16_t port, std::string &error)
{
	StartSockets();
	addrinfo hints{}, *found = nullptr;
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found) != 0) {
		error = "There is no computer with the name " + host + ".";
		return nullptr;
	}
	std::vector<Target> targets;
	for (const addrinfo *a = found; a != nullptr; a = a->ai_next) {
		Target t;
		if (static_cast<size_t>(a->ai_addrlen) > sizeof(t.address)) continue;
		std::memcpy(&t.address, a->ai_addr, a->ai_addrlen);
		t.size = static_cast<socklen_t>(a->ai_addrlen);
		targets.push_back(t);
	}
	freeaddrinfo(found);
	return std::make_unique<TcpLink>(std::move(targets));
}

class TcpListener : public Listener {
public:
	std::vector<Socket> sockets;
	uint16_t port = 0;
	bool only_here = false;

	~TcpListener() override
	{
		for (Socket s : this->sockets) CloseSocket(s);
	}
	uint16_t Port() const override { return this->port; }
	std::unique_ptr<Link> Accept() override
	{
		for (Socket s : this->sockets) {
			sockaddr_storage address{};
			socklen_t size = sizeof(address);
			const Socket client = accept(s, reinterpret_cast<sockaddr *>(&address), &size);
			if (client == NO_SOCKET) continue;
			if (Prepare(client)) return std::make_unique<TcpLink>(client, AddressText(address, size));
			CloseSocket(client);
		}
		return nullptr;
	}

	bool Open(int family, uint16_t wanted)
	{
		const Socket s = ::socket(family, SOCK_STREAM, IPPROTO_TCP);
		if (s == NO_SOCKET) return false;
		sockaddr_storage address{};
		socklen_t size;
		if (family == AF_INET6) {
			SetOption(s, IPPROTO_IPV6, IPV6_V6ONLY, 1);
			auto &a = reinterpret_cast<sockaddr_in6 &>(address);
			a.sin6_family = AF_INET6;
			a.sin6_addr = this->only_here ? in6addr_loopback : in6addr_any;
			a.sin6_port = htons(wanted);
			size = sizeof(a);
		} else {
			auto &a = reinterpret_cast<sockaddr_in &>(address);
			a.sin_family = AF_INET;
			a.sin_addr.s_addr = htonl(this->only_here ? INADDR_LOOPBACK : INADDR_ANY);
			a.sin_port = htons(wanted);
			size = sizeof(a);
		}
#ifndef _WIN32
		/* On Windows this would let two programs use the same port. */
		SetOption(s, SOL_SOCKET, SO_REUSEADDR, 1);
#endif
		if (!SetNonBlocking(s) || bind(s, reinterpret_cast<const sockaddr *>(&address), size) != 0 || listen(s, 8) != 0) {
			CloseSocket(s);
			return false;
		}
		socklen_t got = sizeof(address);
		getsockname(s, reinterpret_cast<sockaddr *>(&address), &got);
		this->port = ntohs(family == AF_INET6 ? reinterpret_cast<const sockaddr_in6 &>(address).sin6_port : reinterpret_cast<const sockaddr_in &>(address).sin_port);
		this->sockets.push_back(s);
		return true;
	}
};

std::unique_ptr<Listener> Listen(uint16_t port, std::string &error, bool only_here)
{
	StartSockets();
	auto listener = std::make_unique<TcpListener>();
	listener->only_here = only_here;
	/* A computer can lack one of the two. */
	const bool four = listener->Open(AF_INET, port);
	const bool six = listener->Open(AF_INET6, four ? listener->port : port);
	if (four || six) return listener;
	error = "Port " + std::to_string(port) + " is in use already.";
	return nullptr;
}

} // namespace rf::net
