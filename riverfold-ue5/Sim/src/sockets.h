// Riverfold: the sockets of Windows and of the others, under one name. Only for wire.cpp and router.cpp.
#pragma once
#include <chrono>
#include <cstdint>
#include <string>
#ifdef _WIN32
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN
#	endif
#	include <winsock2.h>
#	include <ws2tcpip.h>
#	include <mswsock.h> // SO_CONNECT_TIME.
#	ifdef _MSC_VER
#		pragma comment(lib, "ws2_32.lib")
#	endif
#else
#	include <arpa/inet.h>
#	include <cerrno>
#	include <fcntl.h>
#	include <netdb.h>
#	include <netinet/in.h>
#	include <netinet/tcp.h>
#	include <poll.h>
#	include <sys/socket.h>
#	include <unistd.h>
#endif

namespace rv::online {
namespace {

#ifdef _WIN32
using Socket = SOCKET;
using Watched = WSAPOLLFD;
inline constexpr Socket NONE = INVALID_SOCKET;
inline constexpr int QUIET = 0, REFUSED = WSAECONNREFUSED;
inline void Shut(Socket s) { closesocket(s); }
inline int Error() { return WSAGetLastError(); }
inline bool Later(int e) { return e == WSAEWOULDBLOCK || e == WSAEINTR || e == WSAEINPROGRESS; }
inline void NoWaiting(Socket s) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); }
inline int Ask(Watched *list, size_t count, int milliseconds) { return WSAPoll(list, ULONG(count), milliseconds); }
inline void Begin() { static const bool once = [] { WSADATA data; return WSAStartup(MAKEWORD(2, 2), &data) == 0; }(); (void)once; }
inline std::string Words(int e)
{
	if (e == WSAECONNREFUSED) return "Nobody answers at this address. Is the game open there, and does the firewall let it through?";
	if (e == WSAETIMEDOUT || e == WSAEHOSTUNREACH || e == WSAENETUNREACH) return "This computer cannot be reached.";
	if (e == WSAECONNRESET || e == WSAECONNABORTED) return "The other side broke the connection.";
	if (e == WSAEADDRINUSE) return "Another program uses this port already. Choose another number.";
	return "The connection broke (" + std::to_string(e) + ").";
}
#else
using Socket = int;
using Watched = pollfd;
inline constexpr Socket NONE = -1;
#	ifdef MSG_NOSIGNAL
inline constexpr int QUIET = MSG_NOSIGNAL;
#	else
inline constexpr int QUIET = 0;
#	endif
inline constexpr int REFUSED = ECONNREFUSED;
inline void Shut(Socket s) { ::close(s); }
inline int Error() { return errno; }
inline bool Later(int e) { return e == EWOULDBLOCK || e == EAGAIN || e == EINTR || e == EINPROGRESS; }
inline void NoWaiting(Socket s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
inline int Ask(Watched *list, size_t count, int milliseconds) { return ::poll(list, nfds_t(count), milliseconds); }
inline void Begin() {}
inline std::string Words(int e)
{
	if (e == ECONNREFUSED) return "Nobody answers at this address. Is the game open there, and does the firewall let it through?";
	if (e == ETIMEDOUT || e == EHOSTUNREACH || e == ENETUNREACH) return "This computer cannot be reached.";
	if (e == ECONNRESET || e == EPIPE) return "The other side broke the connection.";
	if (e == EADDRINUSE) return "Another program uses this port already. Choose another number.";
	return "The connection broke (" + std::to_string(e) + ").";
}
#endif

/** A home address: 10.x, 172.16 to 31, 192.168, 169.254, and this computer. */
inline bool HomeNumber(uint32_t n) { return n >> 24 == 10 || n >> 20 == 0xac1 || n >> 16 == 0xc0a8 || n >> 16 == 0xa9fe || n >> 24 == 127; }

inline double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

} // namespace
} // namespace rv::online
